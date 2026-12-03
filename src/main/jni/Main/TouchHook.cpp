#include <android/input.h>
#include <android/log.h>
#include <dlfcn.h>

#include <dobby.h>
#define TOUCH_TAG "ImGuiTouch"
#define TOUCH_LOGD(...) __android_log_print(ANDROID_LOG_DEBUG, TOUCH_TAG, __VA_ARGS__)
#define TOUCH_LOGE(...) __android_log_print(ANDROID_LOG_ERROR, TOUCH_TAG, __VA_ARGS__)

// From pradaxca.cpp — now takes pointer count so multi-finger UP is handled correctly
extern "C" void ImGui_SetTouchEvent(int action, float x, float y, int pointerCount);

// Original function pointer
static int (*orig_AInputQueue_getEvent)(AInputQueue* queue, AInputEvent** outEvent) = nullptr;

static int hooked_AInputQueue_getEvent(AInputQueue* queue, AInputEvent** outEvent)
{
    int res = orig_AInputQueue_getEvent(queue, outEvent);

    if (res >= 0 && outEvent && *outEvent)
    {
        AInputEvent* ev = *outEvent;

        int32_t type = AInputEvent_getType(ev);
        if (type == AINPUT_EVENT_TYPE_MOTION)
        {
            int32_t action       = AMotionEvent_getAction(ev);
            int32_t pointerCount = (int32_t)AMotionEvent_getPointerCount(ev);

            // Always track primary pointer (index 0) for cursor position
            float x = AMotionEvent_getX(ev, 0);
            float y = AMotionEvent_getY(ev, 0);

            // Send to ImGui bridge
            ImGui_SetTouchEvent(action, x, y, pointerCount);
        }
    }

    return res;
}

__attribute__((constructor))
static void InitTouchHook()
{
    // libandroid.so exports AInputQueue_getEvent
    void* symbol = DobbySymbolResolver("libandroid.so", "AInputQueue_getEvent");
    if (symbol == NULL)
    {
        TOUCH_LOGE("DobbySymbolResolver failed to find AInputQueue_getEvent");
        return;
    }
//@pradaxca
    dobby_enable_near_branch_trampoline();
    
    int ret = DobbyHook(symbol,
                       (void*)hooked_AInputQueue_getEvent,
                       (void**)&orig_AInputQueue_getEvent);
    if (ret != 0)
    {
        TOUCH_LOGE("DobbyHook AInputQueue_getEvent failed: %d", ret);
        return;
    }

    TOUCH_LOGD("Touch hook installed on AInputQueue_getEvent using Dobby");
}