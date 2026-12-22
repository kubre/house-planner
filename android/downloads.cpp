#include "planner.h"
#include <android/native_activity.h>
#include <time.h>
#include <unistd.h>

static bool failed(JNIEnv *env) {
    if (!env->ExceptionCheck()) return false;
    env->ExceptionClear();
    return true;
}

static bool writeDownload(JNIEnv *env,jobject activity,const char *name,FileType type) {
    jclass context=env->GetObjectClass(activity);
    jmethodID service=env->GetMethodID(context,"getContentResolver","()Landroid/content/ContentResolver;");
    jobject resolver=env->CallObjectMethod(activity,service);
    if (failed(env) || !resolver) return false;
    jclass store=env->FindClass("android/provider/MediaStore$Downloads");
    if (failed(env) || !store) return false;
    jfieldID external=env->GetStaticFieldID(store,"EXTERNAL_CONTENT_URI","Landroid/net/Uri;");
    jobject collection=env->GetStaticObjectField(store,external);
    jclass content=env->FindClass("android/content/ContentValues");
    jobject values=env->NewObject(content,env->GetMethodID(content,"<init>","()V"));
    jmethodID put=env->GetMethodID(content,"put","(Ljava/lang/String;Ljava/lang/String;)V");
    const char *mime=type==Document ? "application/pdf" : type==Editable ? "application/octet-stream" : "image/png";
    env->CallVoidMethod(values,put,env->NewStringUTF("_display_name"),env->NewStringUTF(name));
    env->CallVoidMethod(values,put,env->NewStringUTF("mime_type"),env->NewStringUTF(mime));
    env->CallVoidMethod(values,put,env->NewStringUTF("is_pending"),env->NewStringUTF("1"));
    jclass access=env->GetObjectClass(resolver);
    jmethodID insert=env->GetMethodID(access,"insert","(Landroid/net/Uri;Landroid/content/ContentValues;)Landroid/net/Uri;");
    jobject uri=env->CallObjectMethod(resolver,insert,collection,values);
    if (failed(env) || !uri) return false;
    jmethodID open=env->GetMethodID(access,"openFileDescriptor","(Landroid/net/Uri;Ljava/lang/String;)Landroid/os/ParcelFileDescriptor;");
    jobject parcel=env->CallObjectMethod(resolver,open,uri,env->NewStringUTF("w"));
    bool ok=false;
    if (!failed(env) && parcel) {
        jclass file=env->GetObjectClass(parcel);
        int handle=env->CallIntMethod(parcel,env->GetMethodID(file,"detachFd","()I"));
        if (!failed(env) && handle>=0) {
            FILE *out=fdopen(handle,"wb");
            if (out) {
                ok=writeDrawing(out,type);
                if (fclose(out)) ok=false;
            } else close(handle);
        }
    }
    if (ok) {
        env->CallVoidMethod(values,env->GetMethodID(content,"clear","()V"));
        env->CallVoidMethod(values,put,env->NewStringUTF("is_pending"),env->NewStringUTF("0"));
        jmethodID update=env->GetMethodID(access,"update","(Landroid/net/Uri;Landroid/content/ContentValues;Ljava/lang/String;[Ljava/lang/String;)I");
        int count=env->CallIntMethod(resolver,update,uri,values,nullptr,nullptr);
        if (!failed(env) && count==1) return true;
    }
    jmethodID discard=env->GetMethodID(access,"delete","(Landroid/net/Uri;Ljava/lang/String;[Ljava/lang/String;)I");
    env->CallIntMethod(resolver,discard,uri,nullptr,nullptr);
    failed(env);
    return false;
}

void saveDownload(ANativeActivity *activity,FileType type) {
    time_t timeNow=time(nullptr);
    char stamp[32],title[112],name[160];
    strftime(stamp,sizeof(stamp),"%Y-%m-%d %H-%M-%S",localtime(&timeNow));
    const char *extension=type==Document ? "pdf" : type==Editable ? "house" : "png";
    exportName(title,sizeof(title),type);
    snprintf(name,sizeof(name),"%s %s.%s",title,stamp,extension);
    bool ok=false;
    if (activity->sdkVersion>=29) {
        JNIEnv *env=nullptr;
        if (activity->vm->AttachCurrentThread(&env,nullptr)==JNI_OK) {
            ok=writeDownload(env,activity->clazz,name,type);
            activity->vm->DetachCurrentThread();
        }
        if (ok) notify(type==Document ? "PDF saved in Downloads." : type==Editable ? "Plan saved in Downloads." : "Image saved in Downloads.");
    } else if (activity->externalDataPath) {
        char path[1200];
        snprintf(path,sizeof(path),"%s/%s",activity->externalDataPath,name);
        if (access(path,F_OK)!=0) ok=exportDrawing(path,type);
        if (ok) notify("Saved in the app’s external files folder.");
    }
    if (!ok) notify("Could not save this file. Check available space.",true);
}

void pulse(ANativeActivity *activity,int effect) {
    JNIEnv *env=nullptr;
    if (activity->vm->AttachCurrentThread(&env,nullptr)!=JNI_OK) return;
    jobject host=activity->clazz;
    jclass context=env->GetObjectClass(host);
    jmethodID method=env->GetMethodID(context,"pulse","(I)V");
    if (method) env->CallVoidMethod(host,method,effect);
    failed(env);
    activity->vm->DetachCurrentThread();
}

static bool textEquals(JNIEnv *env,jstring value,const char *text) {
    if (!value) return false;
    const char *utf=env->GetStringUTFChars(value,nullptr);
    if (!utf) return false;
    bool equal=!strcmp(utf,text);
    env->ReleaseStringUTFChars(value,utf);
    return equal;
}

static bool storeAttachment(JNIEnv *env,jobject activity,jobject uri,const char *directory) {
    jclass location=env->FindClass("android/net/Uri");
    if (!uri || !env->IsInstanceOf(uri,location)) return false;
    jmethodID scheme=env->GetMethodID(location,"getScheme","()Ljava/lang/String;");
    jstring name=(jstring)env->CallObjectMethod(uri,scheme);
    if (failed(env) || !textEquals(env,name,"content")) return false;
    jclass context=env->GetObjectClass(activity);
    jmethodID method=env->GetMethodID(context,"getContentResolver","()Landroid/content/ContentResolver;");
    jobject resolver=env->CallObjectMethod(activity,method);
    if (failed(env) || !resolver) return false;
    jmethodID open=env->GetMethodID(env->GetObjectClass(resolver),"openFileDescriptor","(Landroid/net/Uri;Ljava/lang/String;)Landroid/os/ParcelFileDescriptor;");
    jobject parcel=env->CallObjectMethod(resolver,open,uri,env->NewStringUTF("r"));
    if (failed(env) || !parcel) return false;
    int handle=env->CallIntMethod(parcel,env->GetMethodID(env->GetObjectClass(parcel),"detachFd","()I"));
    if (failed(env) || handle<0) return false;
    FILE *stream=fdopen(handle,"rb");
    if (!stream) {close(handle);return false;}
    Plan plan;
    bool valid=readPlan(stream,plan);
    fclose(stream);
    return valid && keepDesign(plan,directory);
}

int planPicker(ANativeActivity *activity,bool open) {
    JNIEnv *env=nullptr;
    if (activity->vm->AttachCurrentThread(&env,nullptr)!=JNI_OK) return -1;
    jobject host=activity->clazz;
    jclass context=env->GetObjectClass(host);
    int result=0;
    if (open) {
        jmethodID choose=env->GetMethodID(context,"choosePlan","()V");
        if (choose) env->CallVoidMethod(host,choose);
    } else {
        jmethodID take=env->GetMethodID(context,"takePlan","()Landroid/net/Uri;");
        jobject uri=take ? env->CallObjectMethod(host,take) : nullptr;
        if (!failed(env) && uri) result=storeAttachment(env,host,uri,saveDirectory) ? 1 : -1;
    }
    if (failed(env)) result=-1;
    activity->vm->DetachCurrentThread();
    return result;
}

static int receivePlan(JNIEnv *env,jobject activity,const char *directory) {
    jclass context=env->GetObjectClass(activity);
    jobject intent=env->CallObjectMethod(activity,env->GetMethodID(context,"getIntent","()Landroid/content/Intent;"));
    if (failed(env) || !intent) return 0;
    jclass message=env->GetObjectClass(intent);
    jstring action=(jstring)env->CallObjectMethod(intent,env->GetMethodID(message,"getAction","()Ljava/lang/String;"));
    if (failed(env)) return 0;
    jobject uri=nullptr;
    if (textEquals(env,action,"android.intent.action.VIEW")) {
        uri=env->CallObjectMethod(intent,env->GetMethodID(message,"getData","()Landroid/net/Uri;"));
    } else if (textEquals(env,action,"android.intent.action.SEND")) {
        jmethodID extra=env->GetMethodID(message,"getParcelableExtra","(Ljava/lang/String;)Landroid/os/Parcelable;");
        uri=env->CallObjectMethod(intent,extra,env->NewStringUTF("android.intent.extra.STREAM"));
    } else return 0;
    if (failed(env)) return -1;
    return storeAttachment(env,activity,uri,directory) ? 1 : -1;
}

int receivePlan(ANativeActivity *activity,const char *directory) {
    JNIEnv *env=nullptr;
    if (activity->vm->AttachCurrentThread(&env,nullptr)!=JNI_OK) return 0;
    int result=receivePlan(env,activity->clazz,directory);
    failed(env);
    activity->vm->DetachCurrentThread();
    return result;
}
