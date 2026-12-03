#include <jni.h>
#include <android/native_activity.h>
#include <android/log.h>
#include <cstring>

#define TAG "NativeHelper"
#define LOGD(...) __android_log_print(ANDROID_LOG_DEBUG, TAG, __VA_ARGS__)
#define LOGE(...) __android_log_print(ANDROID_LOG_ERROR, TAG, __VA_ARGS__)

static JavaVM* g_vm = nullptr;
static ANativeActivity g_nativeActivity{};
static bool g_initialized = false;

extern "C" void InitNativeActivityHelper(JavaVM* vm)
{
    g_vm = vm;
    LOGD("NativeActivityHelper captured JavaVM: %p", vm);
}


static jobject GetCurrentActivity(JNIEnv* env)
{
    jclass activityThreadCls =
        env->FindClass("android/app/ActivityThread");
    if (!activityThreadCls)
        return nullptr;

    jmethodID currentActivityThread =
        env->GetStaticMethodID(
            activityThreadCls,
            "currentActivityThread",
            "()Landroid/app/ActivityThread;");
    if (!currentActivityThread)
        return nullptr;

    jobject activityThread =
        env->CallStaticObjectMethod(
            activityThreadCls,
            currentActivityThread);
    if (!activityThread)
        return nullptr;

    jfieldID mActivitiesField =
        env->GetFieldID(
            activityThreadCls,
            "mActivities",
            "Landroid/util/ArrayMap;");
    if (!mActivitiesField)
        return nullptr;

    jobject mActivities =
        env->GetObjectField(activityThread, mActivitiesField);
    if (!mActivities)
        return nullptr;

    jclass arrayMapCls = env->GetObjectClass(mActivities);

    jmethodID valuesMethod =
        env->GetMethodID(
            arrayMapCls,
            "values",
            "()Ljava/util/Collection;");
    if (!valuesMethod)
        return nullptr;

    jobject values =
        env->CallObjectMethod(mActivities, valuesMethod);
    if (!values)
        return nullptr;

    jclass collectionCls = env->GetObjectClass(values);

    jmethodID iteratorMethod =
        env->GetMethodID(
            collectionCls,
            "iterator",
            "()Ljava/util/Iterator;");
    if (!iteratorMethod)
        return nullptr;

    jobject iterator =
        env->CallObjectMethod(values, iteratorMethod);
    if (!iterator)
        return nullptr;

    jclass iteratorCls = env->GetObjectClass(iterator);

    jmethodID hasNext =
        env->GetMethodID(iteratorCls, "hasNext", "()Z");
    jmethodID next =
        env->GetMethodID(iteratorCls, "next", "()Ljava/lang/Object;");

    while (env->CallBooleanMethod(iterator, hasNext))
    {
        jobject record =
            env->CallObjectMethod(iterator, next);
        if (!record)
            continue;

        jclass recordCls = env->GetObjectClass(record);

        jfieldID activityField =
            env->GetFieldID(
                recordCls,
                "activity",
                "Landroid/app/Activity;");
        if (!activityField)
            continue;

        jobject activity =
            env->GetObjectField(record, activityField);
        if (activity)
            return activity;
    }

    return nullptr;
}

extern "C"
ANativeActivity* GetANativeActivity()
{
    if (g_initialized)
        return &g_nativeActivity;

    if (!g_vm)
        return nullptr;

    JNIEnv* env = nullptr;
    if (g_vm->AttachCurrentThread(&env, nullptr) != JNI_OK)
        return nullptr;

    jobject activity = GetCurrentActivity(env);
    if (!activity)
        return nullptr;

    memset(&g_nativeActivity, 0, sizeof(g_nativeActivity));
    g_nativeActivity.vm    = g_vm;
    g_nativeActivity.env   = env;
    g_nativeActivity.clazz = env->NewGlobalRef(activity);

    g_initialized = true;

    
    return &g_nativeActivity;
}