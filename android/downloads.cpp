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
    char stamp[32],name[112];
    strftime(stamp,sizeof(stamp),"%Y-%m-%d %H-%M-%S",localtime(&timeNow));
    const char *extension=type==Document ? "pdf" : type==Editable ? "house" : "png";
    snprintf(name,sizeof(name),"House plan %s.%s",stamp,extension);
    bool ok=false;
    if (activity->sdkVersion>=29) {
        JNIEnv *env=nullptr;
        if (activity->vm->AttachCurrentThread(&env,nullptr)==JNI_OK) {
            ok=writeDownload(env,activity->clazz,name,type);
            activity->vm->DetachCurrentThread();
        }
        if (ok) notify(type==Document ? "PDF saved in Downloads." : "Plan saved in Downloads.");
    } else if (activity->externalDataPath) {
        char path[1200];
        snprintf(path,sizeof(path),"%s/%s",activity->externalDataPath,name);
        if (access(path,F_OK)!=0) ok=exportDrawing(path,type);
        if (ok) notify("Saved in the app’s external files folder.");
    }
    if (!ok) notify("Could not save this file. Check available space.",true);
}
