#pragma once

#include <stdlib.h>
#include <string.h>

template<typename T, int localCount=24>
struct Records {
    static_assert(__is_trivially_copyable(T));
    int count=0,capacity=localCount;
    T local[localCount];
    T *data=local;

    Records()=default;
    explicit Records(int length) { resize(length); }
    Records(const Records &source) { *this=source; }
    ~Records() { release(); }

    T &operator[](int i) { return data[i]; }
    const T &operator[](int i) const { return data[i]; }

    void release() {
        if (data!=local) free(data);
        data=local;
        capacity=localCount;
        count=0;
    }

    void reserve(int length) {
        if (length<=capacity) return;
        int size=length<capacity*2 ? capacity*2 : length;
        T *items=(T *)malloc(sizeof(T)*size);
        if (!items) abort();
        if (count) memcpy(items,data,count*sizeof(T));
        if (data!=local) free(data);
        data=items;
        capacity=size;
    }

    void resize(int length) { reserve(length);count=length; }

    void clear(int length) {
        count=0;
        resize(length);
        memset(data,0,sizeof(T)*length);
    }

    T &append() {
        if (count==capacity) reserve(count+1);
        return data[count++];
    }

    Records &operator=(const Records &source) {
        if (this!=&source) {
            count=0;
            resize(source.count);
            if (count) memcpy(data,source.data,count*sizeof(T));
        }
        return *this;
    }

    bool operator==(const Records &other) const {
        if (count!=other.count) return false;
        for (int i=0;i<count;++i) if (!(data[i]==other[i])) return false;
        return true;
    }
};
