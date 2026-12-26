#pragma once
#if defined(__ANDROID__) && !defined(USE_PHYSFS)
#include <SDL.h>
#include <SDL_system.h>
#include <jni.h>
#include <cstring>
#include <cstdlib>
#include <unistd.h>
#include <cstdio>
#include <string>
#include <vector>
static inline bool safReadEnabled() { return getenv("EDUKE32_SAF_READ_TREE") != nullptr; }
static inline int safOpenRead(char const *name)
{
    if(!safReadEnabled() || !name || !*name) return -1;
    if(!strncmp(name,"saf://",6))name+=6;
    if(!*name)return -1;
    auto *env=static_cast<JNIEnv *>(SDL_AndroidGetJNIEnv());
    auto activity=env?static_cast<jobject>(SDL_AndroidGetActivity()):nullptr;
    if(!activity)return -1;
    auto cls=env->GetObjectClass(activity);
    auto method=cls?env->GetMethodID(cls,"safOpen","(Ljava/lang/String;)I"):nullptr;
    auto arg=env->NewStringUTF(name);
    int fd=(method&&arg)?env->CallIntMethod(activity,method,arg):-1;
    if(env->ExceptionCheck()){env->ExceptionClear();fd=-1;}
    if(arg)env->DeleteLocalRef(arg);
    if(cls)env->DeleteLocalRef(cls);
    env->DeleteLocalRef(activity);
    return fd;
}
static inline bool safResourceExists(char const *name)
{
    if(!safReadEnabled()||!name||!*name)return false;
    if(!strncmp(name,"saf://",6))name+=6;
    auto *env=static_cast<JNIEnv *>(SDL_AndroidGetJNIEnv());
    auto activity=env?static_cast<jobject>(SDL_AndroidGetActivity()):nullptr;
    if(!activity)return false;
    auto cls=env->GetObjectClass(activity);
    auto method=cls?env->GetMethodID(cls,"safExists","(Ljava/lang/String;)Z"):nullptr;
    auto arg=env->NewStringUTF(name);
    bool exists=method&&arg&&env->CallBooleanMethod(activity,method,arg);
    if(env->ExceptionCheck()){env->ExceptionClear();exists=false;}
    if(arg)env->DeleteLocalRef(arg);
    if(cls)env->DeleteLocalRef(cls);
    env->DeleteLocalRef(activity);
    return exists;
}
static inline bool safFileExists(char const *name)
{
    int fd=safOpenRead(name);
    if(fd<0)return false;
    close(fd);return true;
}
static inline FILE *safFopenRead(char const *name)
{
    int fd=safOpenRead(name);
    if(fd<0)return nullptr;
    FILE *f=fdopen(fd,"rb");
    if(!f)close(fd);
    return f;
}
static inline std::vector<std::string> safListEntries(char const *path,bool folders)
{
    std::vector<std::string> result;
    if(!safReadEnabled()||!path)return result;
    if(!strncmp(path,"saf://",6))path+=6;
    auto *env=static_cast<JNIEnv *>(SDL_AndroidGetJNIEnv());
    auto activity=env?static_cast<jobject>(SDL_AndroidGetActivity()):nullptr;
    if(!activity)return result;
    auto cls=env->GetObjectClass(activity);
    auto method=cls?env->GetMethodID(cls,"safList","(Ljava/lang/String;Z)[Ljava/lang/String;"):nullptr;
    auto arg=env->NewStringUTF(path);
    auto arr=(method&&arg)?static_cast<jobjectArray>(env->CallObjectMethod(activity,method,arg,jboolean(folders))):nullptr;
    if(env->ExceptionCheck()){env->ExceptionClear();arr=nullptr;}
    if(arr){
        for(jsize i=0;i<env->GetArrayLength(arr);i++){
            auto name=static_cast<jstring>(env->GetObjectArrayElement(arr,i));
            if(!name)continue;
            auto utf=env->GetStringUTFChars(name,nullptr);
            if(utf){result.emplace_back(utf);env->ReleaseStringUTFChars(name,utf);}
            env->DeleteLocalRef(name);
        }
        env->DeleteLocalRef(arr);
    }
    if(arg)env->DeleteLocalRef(arg);
    if(cls)env->DeleteLocalRef(cls);
    env->DeleteLocalRef(activity);
    return result;
}
#endif
