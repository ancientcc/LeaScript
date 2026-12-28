/*
  Simple DirectMedia Layer
  Copyright (C) 1997-2020 Sam Lantinga <slouken@libsdl.org>

  This software is provided 'as-is', without any express or implied
  warranty.  In no event will the authors be held liable for any damages
  arising from the use of this software.

  Permission is granted to anyone to use this software for any purpose,
  including commercial applications, and to alter it and redistribute it
  freely, subject to the following restrictions:

  1. The origin of this software must not be misrepresented; you must not
     claim that you wrote the original software. If you use this software
     in a product, an acknowledgment in the product documentation would be
     appreciated but is not required.
  2. Altered source versions must be plainly marked as such, and must not be
     misrepresented as being the original software.
  3. This notice may not be removed or altered from any source distribution.
*/
#include "../../SDL_internal.h"
#include "SDL_stdinc.h"
#include "SDL_assert.h"
#include "SDL_atomic.h"
#include "SDL_hints.h"
#include "SDL_log.h"
#include "SDL_main.h"
#include "SDL_timer.h"

#ifdef __ANDROID__

#include "SDL_system.h"
#include "SDL_android.h"

#include "keyinfotable.h"

#include "../../events/SDL_events_c.h"
#include "../../video/android/SDL_androidkeyboard.h"
#include "../../video/android/SDL_androidmouse.h"
#include "../../video/android/SDL_androidtouch.h"
#include "../../video/android/SDL_androidvideo.h"
#include "../../video/android/SDL_androidwindow.h"
#include "../../joystick/android/SDL_sysjoystick_c.h"
#include "../../haptic/android/SDL_syshaptic_c.h"

#include <android/log.h>
#include <sys/system_properties.h>
#include <pthread.h>
#include <sys/types.h>
#include <unistd.h>
#include <dlfcn.h>
#include <android/bitmap.h>

#define SDL_JAVA_PREFIX                                 org_libsdl_app
#define CONCAT1(prefix, class, function)                CONCAT2(prefix, class, function)
#define CONCAT2(prefix, class, function)                Java_ ## prefix ## _ ## class ## _ ## function
#define SDL_JAVA_INTERFACE(function)                    CONCAT1(SDL_JAVA_PREFIX, SDLActivity, function)
#define SDL_JAVA_AUDIO_INTERFACE(function)              CONCAT1(SDL_JAVA_PREFIX, SDLAudioManager, function)
#define SDL_JAVA_CONTROLLER_INTERFACE(function)         CONCAT1(SDL_JAVA_PREFIX, SDLControllerManager, function)
#define SDL_JAVA_INTERFACE_INPUT_CONNECTION(function)   CONCAT1(SDL_JAVA_PREFIX, SDLInputConnection, function)

/* Audio encoding definitions */
#define ENCODING_PCM_8BIT   3
#define ENCODING_PCM_16BIT  2
#define ENCODING_PCM_FLOAT  4

/* Java class SDLActivity */
JNIEXPORT void JNICALL SDL_JAVA_INTERFACE(nativeSetupJNI)(
        JNIEnv *env, jclass cls);

JNIEXPORT int JNICALL SDL_JAVA_INTERFACE(nativeRunMain)(
        JNIEnv *env, jclass cls,
        jstring library, jstring function, jobject array);

JNIEXPORT void JNICALL SDL_JAVA_INTERFACE(onNativeDropFile)(
        JNIEnv *env, jclass jcls,
        jstring filename);

JNIEXPORT void JNICALL SDL_JAVA_INTERFACE(nativeSetScreenResolution)(
        JNIEnv *env, jclass jcls,
        jint surfaceWidth, jint surfaceHeight,
        jint deviceWidth, jint deviceHeight, jint format, jfloat rate);

JNIEXPORT void JNICALL SDL_JAVA_INTERFACE(onNativeResize)(
        JNIEnv *env, jclass cls);

JNIEXPORT void JNICALL SDL_JAVA_INTERFACE(onNativeSurfaceCreated)(
        JNIEnv *env, jclass jcls);

JNIEXPORT void JNICALL SDL_JAVA_INTERFACE(onNativeSurfaceChanged)(
        JNIEnv *env, jclass jcls);

JNIEXPORT void JNICALL SDL_JAVA_INTERFACE(onNativeSurfaceDestroyed)(
        JNIEnv *env, jclass jcls);

JNIEXPORT void JNICALL SDL_JAVA_INTERFACE(onNativeKeyDown)(
        JNIEnv *env, jclass jcls,
        jint keycode);

JNIEXPORT void JNICALL SDL_JAVA_INTERFACE(onNativeKeyUp)(
        JNIEnv *env, jclass jcls,
        jint keycode);

JNIEXPORT jboolean JNICALL SDL_JAVA_INTERFACE(onNativeSoftReturnKey)(
        JNIEnv *env, jclass jcls);

JNIEXPORT void JNICALL SDL_JAVA_INTERFACE(onNativeKeyboardFocusLost)(
        JNIEnv *env, jclass jcls);

JNIEXPORT void JNICALL SDL_JAVA_INTERFACE(onNativeKeyboardHeightChanged)(
        JNIEnv *env, jclass jcls,
        jint height);

JNIEXPORT void JNICALL SDL_JAVA_INTERFACE(onNativeTouch)(
        JNIEnv *env, jclass jcls,
        jint touch_device_id_in, jint pointer_finger_id_in,
        jint action, jfloat x, jfloat y, jfloat p);

JNIEXPORT void JNICALL SDL_JAVA_INTERFACE(onNativeMouse)(
        JNIEnv *env, jclass jcls,
        jint button, jint action, jfloat x, jfloat y, jboolean relative);

JNIEXPORT void JNICALL SDL_JAVA_INTERFACE(onNativeAccel)(
        JNIEnv *env, jclass jcls,
        jfloat x, jfloat y, jfloat z);

JNIEXPORT void JNICALL SDL_JAVA_INTERFACE(onNativeClipboardChanged)(
        JNIEnv *env, jclass jcls);

JNIEXPORT void JNICALL SDL_JAVA_INTERFACE(nativeLowMemory)(
        JNIEnv *env, jclass cls);

JNIEXPORT void JNICALL SDL_JAVA_INTERFACE(nativeSendQuit)(
        JNIEnv *env, jclass cls);

JNIEXPORT void JNICALL SDL_JAVA_INTERFACE(nativeQuit)(
        JNIEnv *env, jclass cls);

JNIEXPORT void JNICALL SDL_JAVA_INTERFACE(nativePause)(
        JNIEnv *env, jclass cls);

JNIEXPORT void JNICALL SDL_JAVA_INTERFACE(nativeResume)(
        JNIEnv *env, jclass cls);

JNIEXPORT void JNICALL SDL_JAVA_INTERFACE(nativeFocusChanged)(
        JNIEnv *env, jclass cls, jboolean hasFocus);

JNIEXPORT jstring JNICALL SDL_JAVA_INTERFACE(nativeGetHint)(
        JNIEnv *env, jclass cls,
        jstring name);

JNIEXPORT void JNICALL SDL_JAVA_INTERFACE(nativeSetenv)(
        JNIEnv *env, jclass cls,
        jstring name, jstring value);

JNIEXPORT void JNICALL SDL_JAVA_INTERFACE(onNativeOrientationChanged)(
        JNIEnv *env, jclass cls,
        jint orientation);

JNIEXPORT void JNICALL SDL_JAVA_INTERFACE(nativeAddTouch)(
        JNIEnv* env, jclass cls,
        jint touchId, jstring name);

JNIEXPORT void JNICALL SDL_JAVA_INTERFACE(nativePermissionResult)(
        JNIEnv* env, jclass cls,
        jint requestCode, jboolean result);

/* JNI function declarations related to screen recording. */
JNIEXPORT void JNICALL SDL_JAVA_INTERFACE(nativeOnRecordingStarted)(
        JNIEnv *env, jclass jcls);

JNIEXPORT void JNICALL SDL_JAVA_INTERFACE(nativeOnRecordingStopped)(
        JNIEnv *env, jclass jcls,
        jstring filePath);

JNIEXPORT void JNICALL SDL_JAVA_INTERFACE(nativeOnRecordingError)(
        JNIEnv *env, jclass jcls,
        jstring error);

JNIEXPORT void JNICALL SDL_JAVA_INTERFACE(nativeOnAlipayResult)(
        JNIEnv *env, jclass cls,
        jstring resultStatus, jstring resultInfo);

static JNINativeMethod SDLActivity_tab[] = {
    { "nativeSetupJNI",             "()I", SDL_JAVA_INTERFACE(nativeSetupJNI) },
    { "nativeRunMain",              "(Ljava/lang/String;Ljava/lang/String;Ljava/lang/Object;)I", SDL_JAVA_INTERFACE(nativeRunMain) },
    { "onNativeDropFile",           "(Ljava/lang/String;)V", SDL_JAVA_INTERFACE(onNativeDropFile) },
    { "nativeSetScreenResolution",  "(IIIIIF)V", SDL_JAVA_INTERFACE(nativeSetScreenResolution) },
    { "onNativeResize",             "()V", SDL_JAVA_INTERFACE(onNativeResize) },
    { "onNativeSurfaceCreated",     "()V", SDL_JAVA_INTERFACE(onNativeSurfaceCreated) },
    { "onNativeSurfaceChanged",     "()V", SDL_JAVA_INTERFACE(onNativeSurfaceChanged) },
    { "onNativeSurfaceDestroyed",   "()V", SDL_JAVA_INTERFACE(onNativeSurfaceDestroyed) },
    { "onNativeKeyDown",            "(I)V", SDL_JAVA_INTERFACE(onNativeKeyDown) },
    { "onNativeKeyUp",              "(I)V", SDL_JAVA_INTERFACE(onNativeKeyUp) },
    { "onNativeSoftReturnKey",      "()Z", SDL_JAVA_INTERFACE(onNativeSoftReturnKey) },
    { "onNativeKeyboardFocusLost",  "()V", SDL_JAVA_INTERFACE(onNativeKeyboardFocusLost) },
    { "onNativeKeyboardHeightChanged",  "(I)V", SDL_JAVA_INTERFACE(onNativeKeyboardHeightChanged) },
    { "onNativeTouch",              "(IIIFFF)V", SDL_JAVA_INTERFACE(onNativeTouch) },
    { "onNativeMouse",              "(IIFFZ)V", SDL_JAVA_INTERFACE(onNativeMouse) },
    { "onNativeAccel",              "(FFF)V", SDL_JAVA_INTERFACE(onNativeAccel) },
    { "onNativeClipboardChanged",   "()V", SDL_JAVA_INTERFACE(onNativeClipboardChanged) },
    { "nativeLowMemory",            "()V", SDL_JAVA_INTERFACE(nativeLowMemory) },
    { "nativeSendQuit",             "()V", SDL_JAVA_INTERFACE(nativeSendQuit) },
    { "nativeQuit",                 "()V", SDL_JAVA_INTERFACE(nativeQuit) },
    { "nativePause",                "()V", SDL_JAVA_INTERFACE(nativePause) },
    { "nativeResume",               "()V", SDL_JAVA_INTERFACE(nativeResume) },
    { "nativeFocusChanged",         "(Z)V", SDL_JAVA_INTERFACE(nativeFocusChanged) },
    { "nativeGetHint",              "(Ljava/lang/String;)Ljava/lang/String;", SDL_JAVA_INTERFACE(nativeGetHint) },
    { "nativeSetenv",               "(Ljava/lang/String;Ljava/lang/String;)V", SDL_JAVA_INTERFACE(nativeSetenv) },
    { "onNativeOrientationChanged", "(I)V", SDL_JAVA_INTERFACE(onNativeOrientationChanged) },
    { "nativeAddTouch",             "(ILjava/lang/String;)V", SDL_JAVA_INTERFACE(nativeAddTouch) },
    { "nativePermissionResult",     "(IZ)V", SDL_JAVA_INTERFACE(nativePermissionResult) },
    /* JNI method mapping related to screen recording. */
    { "nativeOnRecordingStarted",   "()V", SDL_JAVA_INTERFACE(nativeOnRecordingStarted) },
    { "nativeOnRecordingStopped",   "(Ljava/lang/String;)V", SDL_JAVA_INTERFACE(nativeOnRecordingStopped) },
    { "nativeOnRecordingError",     "(Ljava/lang/String;)V", SDL_JAVA_INTERFACE(nativeOnRecordingError) },
    /* JNI method mapping related to alipay. */
    { "nativeOnAlipayResult",     "(Ljava/lang/String;Ljava/lang/String;)V", SDL_JAVA_INTERFACE(nativeOnAlipayResult) },
};

/* Java class SDLInputConnection */
JNIEXPORT void JNICALL SDL_JAVA_INTERFACE_INPUT_CONNECTION(nativeCommitText)(
        JNIEnv *env, jclass cls,
        jstring text, jint newCursorPosition);

JNIEXPORT void JNICALL SDL_JAVA_INTERFACE_INPUT_CONNECTION(nativeGenerateScancodeForUnichar)(
        JNIEnv *env, jclass cls,
        jchar chUnicode);

JNIEXPORT void JNICALL SDL_JAVA_INTERFACE_INPUT_CONNECTION(nativeSetComposingText)(
        JNIEnv *env, jclass cls,
        jstring text, jint newCursorPosition);

static JNINativeMethod SDLInputConnection_tab[] = {
    { "nativeCommitText",                   "(Ljava/lang/String;I)V", SDL_JAVA_INTERFACE_INPUT_CONNECTION(nativeCommitText) },
    { "nativeGenerateScancodeForUnichar",   "(C)V", SDL_JAVA_INTERFACE_INPUT_CONNECTION(nativeGenerateScancodeForUnichar) },
    { "nativeSetComposingText",             "(Ljava/lang/String;I)V", SDL_JAVA_INTERFACE_INPUT_CONNECTION(nativeSetComposingText) }
};

/* Java class SDLAudioManager */
JNIEXPORT void JNICALL SDL_JAVA_AUDIO_INTERFACE(nativeSetupJNI)(
        JNIEnv *env, jclass jcls);

static JNINativeMethod SDLAudioManager_tab[] = {
    { "nativeSetupJNI", "()I", SDL_JAVA_AUDIO_INTERFACE(nativeSetupJNI) }
};

/* Java class SDLControllerManager */
JNIEXPORT void JNICALL SDL_JAVA_CONTROLLER_INTERFACE(nativeSetupJNI)(
        JNIEnv *env, jclass jcls);

JNIEXPORT jint JNICALL SDL_JAVA_CONTROLLER_INTERFACE(onNativePadDown)(
        JNIEnv *env, jclass jcls,
        jint device_id, jint keycode);

JNIEXPORT jint JNICALL SDL_JAVA_CONTROLLER_INTERFACE(onNativePadUp)(
        JNIEnv *env, jclass jcls,
        jint device_id, jint keycode);

JNIEXPORT void JNICALL SDL_JAVA_CONTROLLER_INTERFACE(onNativeJoy)(
        JNIEnv *env, jclass jcls,
        jint device_id, jint axis, jfloat value);

JNIEXPORT void JNICALL SDL_JAVA_CONTROLLER_INTERFACE(onNativeHat)(
        JNIEnv *env, jclass jcls,
        jint device_id, jint hat_id, jint x, jint y);

JNIEXPORT jint JNICALL SDL_JAVA_CONTROLLER_INTERFACE(nativeAddJoystick)(
        JNIEnv *env, jclass jcls,
        jint device_id, jstring device_name, jstring device_desc, jint vendor_id, jint product_id,
        jboolean is_accelerometer, jint button_mask, jint naxes, jint nhats, jint nballs);

JNIEXPORT jint JNICALL SDL_JAVA_CONTROLLER_INTERFACE(nativeRemoveJoystick)(
        JNIEnv *env, jclass jcls,
        jint device_id);

JNIEXPORT jint JNICALL SDL_JAVA_CONTROLLER_INTERFACE(nativeAddHaptic)(
        JNIEnv *env, jclass jcls,
        jint device_id, jstring device_name);

JNIEXPORT jint JNICALL SDL_JAVA_CONTROLLER_INTERFACE(nativeRemoveHaptic)(
        JNIEnv *env, jclass jcls,
        jint device_id);

static JNINativeMethod SDLControllerManager_tab[] = {
    { "nativeSetupJNI",         "()I", SDL_JAVA_CONTROLLER_INTERFACE(nativeSetupJNI) },
    { "onNativePadDown",        "(II)I", SDL_JAVA_CONTROLLER_INTERFACE(onNativePadDown) },
    { "onNativePadUp",          "(II)I", SDL_JAVA_CONTROLLER_INTERFACE(onNativePadUp) },
    { "onNativeJoy",            "(IIF)V", SDL_JAVA_CONTROLLER_INTERFACE(onNativeJoy) },
    { "onNativeHat",            "(IIII)V", SDL_JAVA_CONTROLLER_INTERFACE(onNativeHat) },
    { "nativeAddJoystick",      "(ILjava/lang/String;Ljava/lang/String;IIZIIII)I", SDL_JAVA_CONTROLLER_INTERFACE(nativeAddJoystick) },
    { "nativeRemoveJoystick",   "(I)I", SDL_JAVA_CONTROLLER_INTERFACE(nativeRemoveJoystick) },
    { "nativeAddHaptic",        "(ILjava/lang/String;)I", SDL_JAVA_CONTROLLER_INTERFACE(nativeAddHaptic) },
    { "nativeRemoveHaptic",     "(I)I", SDL_JAVA_CONTROLLER_INTERFACE(nativeRemoveHaptic) }
};


/* Uncomment this to log messages entering and exiting methods in this file */
/* #define DEBUG_JNI */

static void checkJNIReady(void);

/*******************************************************************************
 This file links the Java side of Android with libsdl
*******************************************************************************/
#include <jni.h>


/*******************************************************************************
                               Globals
*******************************************************************************/
static pthread_key_t mThreadKey;
static pthread_once_t key_once = PTHREAD_ONCE_INIT;
static JavaVM *mJavaVM = NULL;

/* Main activity */
static jclass mActivityClass;

/* method signatures */
static jmethodID midClipboardGetText;
static jmethodID midClipboardHasText;
static jmethodID midClipboardSetText;
static jmethodID midCreateCustomCursor;
static jmethodID midGetContext;
static jmethodID midGetDisplayDPI;
static jmethodID midGetManifestEnvironmentVariables;
static jmethodID midGetNativeSurface;
static jmethodID midInitTouch;
static jmethodID midIsAndroidTV;
static jmethodID midIsChromebook;
static jmethodID midIsDeXMode;
static jmethodID midIsScreenKeyboardShown;
static jmethodID midCanScreenKeyboardShown;
static jmethodID midIsTablet;
static jmethodID midManualBackButton;
static jmethodID midMinimizeWindow;
static jmethodID midOpenAPKExpansionInputStream;
static jmethodID midRequestPermission;
static jmethodID midSendMessage;
static jmethodID midSetActivityTitle;
static jmethodID midSetCustomCursor;
static jmethodID midSetOrientation;
static jmethodID midSetRelativeMouseEnabled;
static jmethodID midSetSurfaceViewFormat;
static jmethodID midSetSystemCursor;
static jmethodID midSetWindowStyle;
static jmethodID midShouldMinimizeOnFocusLoss;
static jmethodID midShowTextInput;
static jmethodID midSupportsRelativeMouse;

/* audio manager */
static jclass mAudioManagerClass;

/* method signatures */
static jmethodID midAudioOpen;
static jmethodID midAudioWriteByteBuffer;
static jmethodID midAudioWriteShortBuffer;
static jmethodID midAudioWriteFloatBuffer;
static jmethodID midAudioClose;
static jmethodID midCaptureOpen;
static jmethodID midCaptureReadByteBuffer;
static jmethodID midCaptureReadShortBuffer;
static jmethodID midCaptureReadFloatBuffer;
static jmethodID midCaptureClose;
static jmethodID midAudioSetThreadPriority;

/* controller manager */
static jclass mControllerManagerClass;

/* method signatures */
static jmethodID midPollInputDevices;
static jmethodID midPollHapticDevices;
static jmethodID midHapticRun;
static jmethodID midHapticStop;

static jmethodID midGetDpiScale;
static jmethodID midGetStatusBarHeight;
static jmethodID midGetNavigationHeight;
static jmethodID midEnableStatusBar;
static jmethodID midSetStatusBarColor;
static jmethodID midGetAssetType;
static jmethodID midOpenDir;
static jmethodID midOpenPhoto;
static jmethodID midReadCard;
static jmethodID midSetProperty;
static jmethodID midReboot;
static jmethodID midShutdown;
static jmethodID midSetAppType;
static jmethodID midSetTime;
static jmethodID midUpdateApp;
static jmethodID midNotifyMediaFileAdded;
static jmethodID midOpenUrl;
static jmethodID midGetPublicDir;
static jmethodID midStartScreenRecording;
static jmethodID midStopScreenRecording;
static jmethodID midIsScreenRecording;
static jmethodID midPayWithAlipay;
static jmethodID midGetOsInfo;
static jmethodID midPrintText;
static jmethodID midEnableRelay;
static jmethodID midTurnOnFlashlight;
static jmethodID midTurnOnScreen;
static jmethodID midSetBrightness;
static jmethodID midCreateGUID;

// orbbec
static jmethodID midOrbbecCreateContext;
static jmethodID midOrbbecDestroyContext;

// wifi
static jmethodID midWifiSetEnable;
static jmethodID midWifiGetFlags;
static jmethodID midWifiGetScanResults;
static jmethodID midWifiConnect;
static jmethodID midWifiRemove;

// ble.center
static jmethodID midBleInitCenter;
static jmethodID midBleScanPeripherals;
static jmethodID midBleStopScanPeripherals;
static jmethodID midBleConnectPeripheral;
static jmethodID midBleDisconnectPeripheral;
static jmethodID midBleDiscoverServices;
static jmethodID midBleClearCache;
static jmethodID midBleNotifyCharacteristic;
static jmethodID midBleReadCharacteristic;
static jmethodID midBleWriteCharacteristic;

// ble.peripheral
static jmethodID midPBleStartAdvertising;
static jmethodID midPBleStopAdvertising;
static jmethodID midPBleIsAdvertising;
static jmethodID midPBleWriteCharacteristic;
static jmethodID midPBleCancelConnection;

/* Accelerometer data storage */
static SDL_DisplayOrientation displayOrientation;
static float fLastAccelerometer[3];
static SDL_bool bHasNewData;

static SDL_bool bHasEnvironmentVariables;

static SDL_atomic_t bPermissionRequestPending;
static SDL_bool bPermissionRequestResult;

/*******************************************************************************
                 Functions called by JNI
*******************************************************************************/

/* From http://developer.android.com/guide/practices/jni.html
 * All threads are Linux threads, scheduled by the kernel.
 * They're usually started from managed code (using Thread.start), but they can also be created elsewhere and then
 * attached to the JavaVM. For example, a thread started with pthread_create can be attached with the
 * JNI AttachCurrentThread or AttachCurrentThreadAsDaemon functions. Until a thread is attached, it has no JNIEnv,
 * and cannot make JNI calls.
 * Attaching a natively-created thread causes a java.lang.Thread object to be constructed and added to the "main"
 * ThreadGroup, making it visible to the debugger. Calling AttachCurrentThread on an already-attached thread
 * is a no-op.
 * Note: You can call this function any number of times for the same thread, there's no harm in it
 */

/* From http://developer.android.com/guide/practices/jni.html
 * Threads attached through JNI must call DetachCurrentThread before they exit. If coding this directly is awkward,
 * in Android 2.0 (Eclair) and higher you can use pthread_key_create to define a destructor function that will be
 * called before the thread exits, and call DetachCurrentThread from there. (Use that key with pthread_setspecific
 * to store the JNIEnv in thread-local-storage; that way it'll be passed into your destructor as the argument.)
 * Note: The destructor is not called unless the stored value is != NULL
 * Note: You can call this function any number of times for the same thread, there's no harm in it
 *       (except for some lost CPU cycles)
 */

/* Set local storage value */
static int
Android_JNI_SetEnv(JNIEnv *env) {
    int status = pthread_setspecific(mThreadKey, env);
    if (status < 0) {
        __android_log_print(ANDROID_LOG_ERROR, "SDL", "Failed pthread_setspecific() in Android_JNI_SetEnv() (err=%d)", status);
    }
    return status;
}

/* Get local storage value */
JNIEnv* Android_JNI_GetEnv(void)
{
    /* Get JNIEnv from the Thread local storage */
    JNIEnv *env = pthread_getspecific(mThreadKey);
    if (env == NULL) {
        /* If it fails, try to attach ! (e.g the thread isn't created with SDL_CreateThread() */
        int status;

        /* There should be a JVM */
        if (mJavaVM == NULL) {
            __android_log_print(ANDROID_LOG_ERROR, "SDL", "Failed, there is no JavaVM");
            return NULL;
        }

        /* Attach the current thread to the JVM and get a JNIEnv.
         * It will be detached by pthread_create destructor 'Android_JNI_ThreadDestroyed' */
        status = (*mJavaVM)->AttachCurrentThread(mJavaVM, &env, NULL);
        if (status < 0) {
            __android_log_print(ANDROID_LOG_ERROR, "SDL", "Failed to attach current thread (err=%d)", status);
            return NULL;
        }

        /* Save JNIEnv into the Thread local storage */
        if (Android_JNI_SetEnv(env) < 0) {
            return NULL;
        }
    }

    return env;
}

/* Set up an external thread for using JNI with Android_JNI_GetEnv() */
int Android_JNI_SetupThread(void)
{
    JNIEnv *env;
    int status;

    /* There should be a JVM */
    if (mJavaVM == NULL) {
        __android_log_print(ANDROID_LOG_ERROR, "SDL", "Failed, there is no JavaVM");
        return 0;
    }

    /* Attach the current thread to the JVM and get a JNIEnv.
     * It will be detached by pthread_create destructor 'Android_JNI_ThreadDestroyed' */
    status = (*mJavaVM)->AttachCurrentThread(mJavaVM, &env, NULL);
    if (status < 0) {
        __android_log_print(ANDROID_LOG_ERROR, "SDL", "Failed to attach current thread (err=%d)", status);
        return 0;
    }

    /* Save JNIEnv into the Thread local storage */
    if (Android_JNI_SetEnv(env) < 0) {
        return 0;
    }

    return 1;
}

/* Destructor called for each thread where mThreadKey is not NULL */
static void
Android_JNI_ThreadDestroyed(void *value)
{
    /* The thread is being destroyed, detach it from the Java VM and set the mThreadKey value to NULL as required */
    JNIEnv *env = (JNIEnv *) value;
    if (env != NULL) {
        (*mJavaVM)->DetachCurrentThread(mJavaVM);
        Android_JNI_SetEnv(NULL);
    }
}

/* Creation of local storage mThreadKey */
static void
Android_JNI_CreateKey(void)
{
    int status = pthread_key_create(&mThreadKey, Android_JNI_ThreadDestroyed);
    if (status < 0) {
        __android_log_print(ANDROID_LOG_ERROR, "SDL", "Error initializing mThreadKey with pthread_key_create() (err=%d)", status);
    }
}

static void
Android_JNI_CreateKey_once(void)
{
    int status = pthread_once(&key_once, Android_JNI_CreateKey);
    if (status < 0) {
        __android_log_print(ANDROID_LOG_ERROR, "SDL", "Error initializing mThreadKey with pthread_once() (err=%d)", status);
    }
}

static void
register_methods(JNIEnv *env, const char *classname, JNINativeMethod *methods, int nb)
{
    jclass clazz = (*env)->FindClass(env, classname);
    if (clazz == NULL || (*env)->RegisterNatives(env, clazz, methods, nb) < 0) {
        __android_log_print(ANDROID_LOG_ERROR, "SDL", "Failed to register methods of %s", classname);
        return;
    }
}

/* Library init */
JNIEXPORT jint JNICALL JNI_OnLoad(JavaVM *vm, void *reserved)
{
    mJavaVM = vm;
    JNIEnv *env = NULL;

    if ((*mJavaVM)->GetEnv(mJavaVM, (void **)&env, JNI_VERSION_1_4) != JNI_OK) {
        __android_log_print(ANDROID_LOG_ERROR, "SDL", "Failed to get JNI Env");
        return JNI_VERSION_1_4;
    }

    register_methods(env, "org/libsdl/app/SDLActivity", SDLActivity_tab, SDL_arraysize(SDLActivity_tab));
    register_methods(env, "org/libsdl/app/SDLInputConnection", SDLInputConnection_tab, SDL_arraysize(SDLInputConnection_tab));
    register_methods(env, "org/libsdl/app/SDLAudioManager", SDLAudioManager_tab, SDL_arraysize(SDLAudioManager_tab));
    register_methods(env, "org/libsdl/app/SDLControllerManager", SDLControllerManager_tab, SDL_arraysize(SDLControllerManager_tab));

    return JNI_VERSION_1_4;
}

void checkJNIReady(void)
{
    if (!mActivityClass || !mAudioManagerClass || !mControllerManagerClass) {
        /* We aren't fully initialized, let's just return. */
        return;
    }

    SDL_SetMainReady();
}

/* Activity initialization -- called before SDL_main() to initialize JNI bindings */
JNIEXPORT void JNICALL SDL_JAVA_INTERFACE(nativeSetupJNI)(JNIEnv *env, jclass cls)
{
    __android_log_print(ANDROID_LOG_VERBOSE, "SDL", "nativeSetupJNI()");

    /*
     * Create mThreadKey so we can keep track of the JNIEnv assigned to each thread
     * Refer to http://developer.android.com/guide/practices/design/jni.html for the rationale behind this
     */
    Android_JNI_CreateKey_once();

    /* Save JNIEnv of SDLActivity */
    Android_JNI_SetEnv(env);

    if (mJavaVM == NULL) {
        __android_log_print(ANDROID_LOG_ERROR, "SDL", "failed to found a JavaVM");
    }

    /* Use a mutex to prevent concurrency issues between Java Activity and Native thread code, when using 'Android_Window'.
     * (Eg. Java sending Touch events, while native code is destroying the main SDL_Window. )
     */
    if (Android_ActivityMutex == NULL) {
        Android_ActivityMutex = SDL_CreateMutex(); /* Could this be created twice if onCreate() is called a second time ? */
    }

    if (Android_ActivityMutex == NULL) {
        __android_log_print(ANDROID_LOG_ERROR, "SDL", "failed to create Android_ActivityMutex mutex");
    }


    Android_PauseSem = SDL_CreateSemaphore(0);
    if (Android_PauseSem == NULL) {
        __android_log_print(ANDROID_LOG_ERROR, "SDL", "failed to create Android_PauseSem semaphore");
    }

    Android_ResumeSem = SDL_CreateSemaphore(0);
    if (Android_ResumeSem == NULL) {
        __android_log_print(ANDROID_LOG_ERROR, "SDL", "failed to create Android_ResumeSem semaphore");
    }

    mActivityClass = (jclass)((*env)->NewGlobalRef(env, cls));

    midClipboardGetText = (*env)->GetStaticMethodID(env, mActivityClass, "clipboardGetText", "()Ljava/lang/String;");
    midClipboardHasText = (*env)->GetStaticMethodID(env, mActivityClass, "clipboardHasText", "()Z");
    midClipboardSetText = (*env)->GetStaticMethodID(env, mActivityClass, "clipboardSetText", "(Ljava/lang/String;)V");
    midCreateCustomCursor = (*env)->GetStaticMethodID(env, mActivityClass, "createCustomCursor", "([IIIII)I");
    midGetContext = (*env)->GetStaticMethodID(env, mActivityClass, "getContext","()Landroid/content/Context;");
    midGetDisplayDPI = (*env)->GetStaticMethodID(env, mActivityClass, "getDisplayDPI", "()Landroid/util/DisplayMetrics;");
    midGetManifestEnvironmentVariables = (*env)->GetStaticMethodID(env, mActivityClass, "getManifestEnvironmentVariables", "()Z");
    midGetNativeSurface = (*env)->GetStaticMethodID(env, mActivityClass, "getNativeSurface","()Landroid/view/Surface;");
    midInitTouch = (*env)->GetStaticMethodID(env, mActivityClass, "initTouch", "()V");
    midIsAndroidTV = (*env)->GetStaticMethodID(env, mActivityClass, "isAndroidTV","()Z");
    midIsChromebook = (*env)->GetStaticMethodID(env, mActivityClass, "isChromebook", "()Z");
    midIsDeXMode = (*env)->GetStaticMethodID(env, mActivityClass, "isDeXMode", "()Z");
    midIsScreenKeyboardShown = (*env)->GetStaticMethodID(env, mActivityClass, "isScreenKeyboardShown","()Z");
    midCanScreenKeyboardShown = (*env)->GetStaticMethodID(env, mActivityClass, "canScreenKeyboardShown","()Z");
    midIsTablet = (*env)->GetStaticMethodID(env, mActivityClass, "isTablet", "()Z");
    midManualBackButton = (*env)->GetStaticMethodID(env, mActivityClass, "manualBackButton", "()V");
    midMinimizeWindow = (*env)->GetStaticMethodID(env, mActivityClass, "minimizeWindow","()V");
    midOpenAPKExpansionInputStream = (*env)->GetStaticMethodID(env, mActivityClass, "openAPKExpansionInputStream", "(Ljava/lang/String;)Ljava/io/InputStream;");
    midRequestPermission = (*env)->GetStaticMethodID(env, mActivityClass, "requestPermission", "(Ljava/lang/String;I)V");
    midSendMessage = (*env)->GetStaticMethodID(env, mActivityClass, "sendMessage", "(II)Z");
    midSetActivityTitle = (*env)->GetStaticMethodID(env, mActivityClass, "setActivityTitle","(Ljava/lang/String;)Z");
    midSetCustomCursor = (*env)->GetStaticMethodID(env, mActivityClass, "setCustomCursor", "(I)Z");
    midSetOrientation = (*env)->GetStaticMethodID(env, mActivityClass, "setOrientation","(IIZLjava/lang/String;)V");
    midSetRelativeMouseEnabled = (*env)->GetStaticMethodID(env, mActivityClass, "setRelativeMouseEnabled", "(Z)Z");
    midSetSurfaceViewFormat = (*env)->GetStaticMethodID(env, mActivityClass, "setSurfaceViewFormat","(I)V");
    midSetSystemCursor = (*env)->GetStaticMethodID(env, mActivityClass, "setSystemCursor", "(I)Z");
    midSetWindowStyle = (*env)->GetStaticMethodID(env, mActivityClass, "setWindowStyle","(Z)V");
    midShouldMinimizeOnFocusLoss = (*env)->GetStaticMethodID(env, mActivityClass, "shouldMinimizeOnFocusLoss","()Z");
    midShowTextInput =  (*env)->GetStaticMethodID(env, mActivityClass, "showTextInput", "(IIII)Z");
    midSupportsRelativeMouse = (*env)->GetStaticMethodID(env, mActivityClass, "supportsRelativeMouse", "()Z");

    if (!midClipboardGetText ||
        !midClipboardHasText ||
        !midClipboardSetText ||
        !midCreateCustomCursor ||
        !midGetContext ||
        !midGetDisplayDPI ||
        !midGetManifestEnvironmentVariables ||
        !midGetNativeSurface ||
        !midInitTouch ||
        !midIsAndroidTV ||
        !midIsChromebook ||
        !midIsDeXMode ||
        !midIsScreenKeyboardShown ||
        !midCanScreenKeyboardShown ||
        !midIsTablet ||
        !midManualBackButton ||
        !midMinimizeWindow ||
        !midOpenAPKExpansionInputStream ||
        !midRequestPermission ||
        !midSendMessage ||
        !midSetActivityTitle ||
        !midSetCustomCursor ||
        !midSetOrientation ||
        !midSetRelativeMouseEnabled ||
        !midSetSurfaceViewFormat ||
        !midSetSystemCursor ||
        !midSetWindowStyle ||
        !midShouldMinimizeOnFocusLoss ||
        !midShowTextInput ||
        !midSupportsRelativeMouse) {
        __android_log_print(ANDROID_LOG_WARN, "SDL", "Missing some Java callbacks, do you have the latest version of SDLActivity.java?");
    }

	midGetAssetType = (*env)->GetStaticMethodID(env, mActivityClass,
                                "getAssetType", "(Landroid/content/Context;Ljava/lang/String;Z)I");
	midOpenDir = (*env)->GetStaticMethodID(env, mActivityClass,
                                "opendir", "(Landroid/content/Context;Ljava/lang/String;)Ljava/util/List;");
	midOpenPhoto = (*env)->GetStaticMethodID(env, mActivityClass,
                                "openphoto", "(Landroid/content/Context;)Ljava/lang/String;");
	midGetDpiScale = (*env)->GetStaticMethodID(env, mActivityClass,
                                "getDpiScale", "(Landroid/content/Context;)D");
	midGetStatusBarHeight = (*env)->GetStaticMethodID(env, mActivityClass,
                                "getStatusBarHeight", "(Landroid/content/Context;)I");
    midGetNavigationHeight = (*env)->GetStaticMethodID(env, mActivityClass,
                                "getNavigationHeight", "(Landroid/content/Context;)I");
	midEnableStatusBar = (*env)->GetStaticMethodID(env, mActivityClass,
                                "enableStatusBar", "(Landroid/content/Context;Z)V");
    midSetStatusBarColor = (*env)->GetStaticMethodID(env, mActivityClass,
                                "setStatusBarColor", "(Z)V");

	midReadCard = (*env)->GetStaticMethodID(env, mActivityClass,
                                "readcard", "(Landroid/content/Context;)Ljava/util/List;");
	midSetProperty = (*env)->GetStaticMethodID(env, mActivityClass,
                                "setProperty", "(Ljava/lang/String;Ljava/lang/String;)V");
	midReboot = (*env)->GetStaticMethodID(env, mActivityClass,
                                "reboot", "(I)V");
    midShutdown = (*env)->GetStaticMethodID(env, mActivityClass,
                                "shutdown", "(I)V");
	midSetAppType = (*env)->GetStaticMethodID(env, mActivityClass,
                                "setAppType", "(I)V");
	midSetTime = (*env)->GetStaticMethodID(env, mActivityClass,
                                "setTime", "(Landroid/content/Context;J)Z");
	midUpdateApp = (*env)->GetStaticMethodID(env, mActivityClass,
                                "updateApp", "(Ljava/lang/String;)V");
    midNotifyMediaFileAdded = (*env)->GetStaticMethodID(env, mActivityClass,
                                "notifyMediaFileAdded", "(Ljava/lang/String;)V");
    midOpenUrl = (*env)->GetStaticMethodID(env, mActivityClass,
                                "openUrl", "(Ljava/lang/String;)V");
    midGetPublicDir = (*env)->GetStaticMethodID(env, mActivityClass,
                                "getPublicDir", "(I)Ljava/lang/String;");
    midStartScreenRecording = (*env)->GetStaticMethodID(env, mActivityClass,
                                "startScreenRecording", "(Ljava/lang/String;)Z");
    midStopScreenRecording = (*env)->GetStaticMethodID(env, mActivityClass,
                                "stopScreenRecording", "()Ljava/lang/String;");
    midIsScreenRecording = (*env)->GetStaticMethodID(env, mActivityClass,
                                "isScreenRecording", "()Z");
    midPayWithAlipay = (*env)->GetStaticMethodID(env, mActivityClass,
                                "payWithAlipay", "(Ljava/lang/String;)V");
	midGetOsInfo = (*env)->GetStaticMethodID(env, mActivityClass,
                                "getOsInfo", "()Ljava/util/List;");
	midPrintText = (*env)->GetStaticMethodID(env, mActivityClass,
                                "printText", "([B)Z");
	midEnableRelay = (*env)->GetStaticMethodID(env, mActivityClass,
                                "enableRelay", "(Z)V");
	midTurnOnFlashlight = (*env)->GetStaticMethodID(env, mActivityClass,
                                "turnOnFlashlight", "(I)V");
	midTurnOnScreen = (*env)->GetStaticMethodID(env, mActivityClass,
                                "turnOnScreen", "(Z)V");
	midSetBrightness = (*env)->GetStaticMethodID(env, mActivityClass,
                                "setBrightness", "(I)V");

    // orbbec
    midOrbbecCreateContext = (*env)->GetStaticMethodID(env, mActivityClass,
                                "orbbecCreateContext", "()Z");
    midOrbbecDestroyContext = (*env)->GetStaticMethodID(env, mActivityClass,
                                "orbbecDestroyContext", "()V");

	midCreateGUID = (*env)->GetStaticMethodID(env, mActivityClass,
                                "createGUID", "(Z)Ljava/lang/String;");
    midWifiSetEnable = (*env)->GetStaticMethodID(env, mActivityClass,
                                "wifiSetEnable", "(Z)V");
    midWifiGetFlags = (*env)->GetStaticMethodID(env, mActivityClass,
                                "wifiGetFlags", "()I");
    midWifiGetScanResults = (*env)->GetStaticMethodID(env, mActivityClass,
                                "wifiGetScanResults", "()Ljava/util/List;");
    midWifiConnect = (*env)->GetStaticMethodID(env, mActivityClass,
                                "wifiConnect", "(Ljava/lang/String;Ljava/lang/String;)Z");
    midWifiRemove = (*env)->GetStaticMethodID(env, mActivityClass,
                                "wifiRemove", "(Ljava/lang/String;)Z");
    midBleInitCenter = (*env)->GetStaticMethodID(env, mActivityClass,
                                "bleInitCenter", "(Landroid/content/Context;)Z");
	midBleScanPeripherals = (*env)->GetStaticMethodID(env, mActivityClass,
                                "bleScanPeripherals", "(Landroid/content/Context;Ljava/lang/String;)V");
    midBleStopScanPeripherals = (*env)->GetStaticMethodID(env, mActivityClass,
                                "bleStopScanPeripherals", "(Landroid/content/Context;)V");
    midBleConnectPeripheral = (*env)->GetStaticMethodID(env, mActivityClass,
                                "bleConnectPeripheral", "(Ljava/lang/String;)V");
    midBleDisconnectPeripheral = (*env)->GetStaticMethodID(env, mActivityClass,
                                "bleDisconnectPeripheral", "(Ljava/lang/String;)V");
    midBleDiscoverServices = (*env)->GetStaticMethodID(env, mActivityClass,
                                "bleDiscoverServices", "(Ljava/lang/String;)V");
    midBleClearCache = (*env)->GetStaticMethodID(env, mActivityClass,
                                "bleClearCache", "(Ljava/lang/String;)V");
    midBleNotifyCharacteristic = (*env)->GetStaticMethodID(env, mActivityClass,
                                "bleNotifyCharacteristic", "(Ljava/lang/String;Ljava/lang/String;Ljava/lang/String;Z)V");
    midBleReadCharacteristic = (*env)->GetStaticMethodID(env, mActivityClass,
                                "bleReadCharacteristic", "(Ljava/lang/String;Ljava/lang/String;Ljava/lang/String;)V");
    midBleWriteCharacteristic = (*env)->GetStaticMethodID(env, mActivityClass,
                                "bleWriteCharacteristic", "(Ljava/lang/String;Ljava/lang/String;Ljava/lang/String;[B)V");

    midPBleStartAdvertising = (*env)->GetStaticMethodID(env, mActivityClass,
                                "pbleStartAdvertising", "(Landroid/content/Context;Ljava/lang/String;Ljava/lang/String;I[B)V");
    midPBleStopAdvertising = (*env)->GetStaticMethodID(env, mActivityClass,
                                "pbleStopAdvertising", "(Landroid/content/Context;)V");
    midPBleIsAdvertising = (*env)->GetStaticMethodID(env, mActivityClass,
                                "pbleIsAdvertising", "(Landroid/content/Context;)Z");
    midPBleWriteCharacteristic = (*env)->GetStaticMethodID(env, mActivityClass,
                                "pbleWriteCharacteristic", "(Landroid/content/Context;Ljava/lang/String;[B)V");
    midPBleCancelConnection = (*env)->GetStaticMethodID(env, mActivityClass,
                                "pbleCancelConnection", "(Landroid/content/Context;)V");

	if (!midGetAssetType || !midOpenDir || !midOpenPhoto || !midGetDpiScale || !midGetStatusBarHeight || !midGetNavigationHeight || !midEnableStatusBar || !midReadCard || !midSetProperty || !midReboot || !midShutdown || !midSetAppType || !midSetTime || 
        !midUpdateApp || !midNotifyMediaFileAdded || !midOpenUrl || !midGetPublicDir || !midStartScreenRecording || !midStopScreenRecording || !midIsScreenRecording || midPayWithAlipay ||
        !midGetOsInfo || !midPrintText ||
		!midEnableRelay || !midTurnOnFlashlight || !midTurnOnScreen || !midSetBrightness || !midCreateGUID ||
        !midOrbbecCreateContext || !midOrbbecDestroyContext ||
		!midBleInitCenter || !midBleScanPeripherals || !midBleStopScanPeripherals || !midBleConnectPeripheral || !midBleDisconnectPeripheral || !midBleDiscoverServices || !midBleClearCache ||
        !midWifiSetEnable || !midWifiGetFlags || !midWifiGetScanResults || !midWifiConnect || !midWifiRemove ||
        !midBleNotifyCharacteristic || !midBleReadCharacteristic || !midBleWriteCharacteristic ||
        !midPBleStartAdvertising || !midPBleStopAdvertising || !midPBleIsAdvertising || !midPBleWriteCharacteristic || !midPBleCancelConnection) {
        __android_log_print(ANDROID_LOG_WARN, "SDL", "Missing some Java callbacks[1], do you have the latest version of SDLActivity.java?");
    }

    checkJNIReady();
}

/* Audio initialization -- called before SDL_main() to initialize JNI bindings */
JNIEXPORT void JNICALL SDL_JAVA_AUDIO_INTERFACE(nativeSetupJNI)(JNIEnv *env, jclass cls)
{
    __android_log_print(ANDROID_LOG_VERBOSE, "SDL", "AUDIO nativeSetupJNI()");

    mAudioManagerClass = (jclass)((*env)->NewGlobalRef(env, cls));

    midAudioOpen = (*env)->GetStaticMethodID(env, mAudioManagerClass,
                                "audioOpen", "(IIII)[I");
    midAudioWriteByteBuffer = (*env)->GetStaticMethodID(env, mAudioManagerClass,
                                "audioWriteByteBuffer", "([B)V");
    midAudioWriteShortBuffer = (*env)->GetStaticMethodID(env, mAudioManagerClass,
                                "audioWriteShortBuffer", "([S)V");
    midAudioWriteFloatBuffer = (*env)->GetStaticMethodID(env, mAudioManagerClass,
                                "audioWriteFloatBuffer", "([F)V");
    midAudioClose = (*env)->GetStaticMethodID(env, mAudioManagerClass,
                                "audioClose", "()V");
    midCaptureOpen = (*env)->GetStaticMethodID(env, mAudioManagerClass,
                                "captureOpen", "(IIII)[I");
    midCaptureReadByteBuffer = (*env)->GetStaticMethodID(env, mAudioManagerClass,
                                "captureReadByteBuffer", "([BZ)I");
    midCaptureReadShortBuffer = (*env)->GetStaticMethodID(env, mAudioManagerClass,
                                "captureReadShortBuffer", "([SZ)I");
    midCaptureReadFloatBuffer = (*env)->GetStaticMethodID(env, mAudioManagerClass,
                                "captureReadFloatBuffer", "([FZ)I");
    midCaptureClose = (*env)->GetStaticMethodID(env, mAudioManagerClass,
                                "captureClose", "()V");
    midAudioSetThreadPriority = (*env)->GetStaticMethodID(env, mAudioManagerClass,
                                "audioSetThreadPriority", "(ZI)V");

    if (!midAudioOpen || !midAudioWriteByteBuffer || !midAudioWriteShortBuffer || !midAudioWriteFloatBuffer || !midAudioClose ||
       !midCaptureOpen || !midCaptureReadByteBuffer || !midCaptureReadShortBuffer || !midCaptureReadFloatBuffer || !midCaptureClose || !midAudioSetThreadPriority) {
        __android_log_print(ANDROID_LOG_WARN, "SDL", "Missing some Java callbacks, do you have the latest version of SDLAudioManager.java?");
    }

    checkJNIReady();
}

/* Controller initialization -- called before SDL_main() to initialize JNI bindings */
JNIEXPORT void JNICALL SDL_JAVA_CONTROLLER_INTERFACE(nativeSetupJNI)(JNIEnv *env, jclass cls)
{
    __android_log_print(ANDROID_LOG_VERBOSE, "SDL", "CONTROLLER nativeSetupJNI()");

    mControllerManagerClass = (jclass)((*env)->NewGlobalRef(env, cls));

    midPollInputDevices = (*env)->GetStaticMethodID(env, mControllerManagerClass,
                                "pollInputDevices", "()V");
    midPollHapticDevices = (*env)->GetStaticMethodID(env, mControllerManagerClass,
                                "pollHapticDevices", "()V");
    midHapticRun = (*env)->GetStaticMethodID(env, mControllerManagerClass,
                                "hapticRun", "(IFI)V");
    midHapticStop = (*env)->GetStaticMethodID(env, mControllerManagerClass,
                                "hapticStop", "(I)V");

    if (!midPollInputDevices || !midPollHapticDevices || !midHapticRun || !midHapticStop) {
        __android_log_print(ANDROID_LOG_WARN, "SDL", "Missing some Java callbacks, do you have the latest version of SDLControllerManager.java?");
    }

    checkJNIReady();
}

/* SDL main function prototype */
typedef int (*SDL_main_func)(int argc, char *argv[]);

/* Start up the SDL app */
JNIEXPORT int JNICALL SDL_JAVA_INTERFACE(nativeRunMain)(JNIEnv *env, jclass cls, jstring library, jstring function, jobject array)
{
    int status = -1;
    const char *library_file;
    void *library_handle;

    __android_log_print(ANDROID_LOG_VERBOSE, "SDL", "nativeRunMain()");

    /* Save JNIEnv of SDLThread */
    Android_JNI_SetEnv(env);

    library_file = (*env)->GetStringUTFChars(env, library, NULL);
    library_handle = dlopen(library_file, RTLD_GLOBAL);

    if (!library_handle) {
        /* When deploying android app bundle format uncompressed native libs may not extract from apk to filesystem.
           In this case we should use lib name without path. https://bugzilla.libsdl.org/show_bug.cgi?id=4739 */
        const char *library_name = SDL_strrchr(library_file, '/');
        if (library_name && *library_name) {
            library_name += 1;
            library_handle = dlopen(library_name, RTLD_GLOBAL);
        }
    }

    if (library_handle) {
        const char *function_name;
        SDL_main_func SDL_main;

        function_name = (*env)->GetStringUTFChars(env, function, NULL);
        SDL_main = (SDL_main_func)dlsym(library_handle, function_name);
        if (SDL_main) {
            int i;
            int argc;
            int len;
            char **argv;
            SDL_bool isstack;

            /* Prepare the arguments. */
            len = (*env)->GetArrayLength(env, array);
            argv = SDL_small_alloc(char *, 1 + len + 1, &isstack);  /* !!! FIXME: check for NULL */
            argc = 0;
            /* Use the name "app_process" so PHYSFS_platformCalcBaseDir() works.
               https://bitbucket.org/MartinFelis/love-android-sdl2/issue/23/release-build-crash-on-start
             */
            argv[argc++] = SDL_strdup("app_process");
            for (i = 0; i < len; ++i) {
                const char *utf;
                char *arg = NULL;
                jstring string = (*env)->GetObjectArrayElement(env, array, i);
                if (string) {
                    utf = (*env)->GetStringUTFChars(env, string, 0);
                    if (utf) {
                        arg = SDL_strdup(utf);
                        (*env)->ReleaseStringUTFChars(env, string, utf);
                    }
                    (*env)->DeleteLocalRef(env, string);
                }
                if (!arg) {
                    arg = SDL_strdup("");
                }
                argv[argc++] = arg;
            }
            argv[argc] = NULL;


            /* Run the application. */
            status = SDL_main(argc, argv);

            /* Release the arguments. */
            for (i = 0; i < argc; ++i) {
                SDL_free(argv[i]);
            }
            SDL_small_free(argv, isstack);

        } else {
            __android_log_print(ANDROID_LOG_ERROR, "SDL", "nativeRunMain(): Couldn't find function %s in library %s", function_name, library_file);
        }
        (*env)->ReleaseStringUTFChars(env, function, function_name);

        dlclose(library_handle);

    } else {
        __android_log_print(ANDROID_LOG_ERROR, "SDL", "nativeRunMain(): Couldn't load library %s", library_file);
    }
    (*env)->ReleaseStringUTFChars(env, library, library_file);

    /* This is a Java thread, it doesn't need to be Detached from the JVM.
     * Set to mThreadKey value to NULL not to call pthread_create destructor 'Android_JNI_ThreadDestroyed' */
    Android_JNI_SetEnv(NULL);

    /* Do not issue an exit or the whole application will terminate instead of just the SDL thread */
    /* exit(status); */

    return status;
}

/* Drop file */
JNIEXPORT void JNICALL SDL_JAVA_INTERFACE(onNativeDropFile)(
                                    JNIEnv *env, jclass jcls,
                                    jstring filename)
{
    const char *path = (*env)->GetStringUTFChars(env, filename, NULL);
    SDL_SendDropFile(NULL, path);
    (*env)->ReleaseStringUTFChars(env, filename, path);
    SDL_SendDropComplete(NULL);
}

/* Lock / Unlock Mutex */
void Android_ActivityMutex_Lock(void) {
    SDL_LockMutex(Android_ActivityMutex);
}

void Android_ActivityMutex_Unlock(void) {
    SDL_UnlockMutex(Android_ActivityMutex);
}

/* Lock the Mutex when the Activity is in its 'Running' state */
void Android_ActivityMutex_Lock_Running(void) {
    int pauseSignaled = 0;
    int resumeSignaled = 0;

retry:

    SDL_LockMutex(Android_ActivityMutex);

    pauseSignaled = SDL_SemValue(Android_PauseSem);
    resumeSignaled = SDL_SemValue(Android_ResumeSem);

    if (pauseSignaled > resumeSignaled) {
        SDL_UnlockMutex(Android_ActivityMutex);
        SDL_Delay(50);
        goto retry;
    }
}

/* Set screen resolution */
JNIEXPORT void JNICALL SDL_JAVA_INTERFACE(nativeSetScreenResolution)(
                                    JNIEnv *env, jclass jcls,
                                    jint surfaceWidth, jint surfaceHeight,
                                    jint deviceWidth, jint deviceHeight, jint format, jfloat rate)
{
    SDL_LockMutex(Android_ActivityMutex);

    Android_SetScreenResolution(surfaceWidth, surfaceHeight, deviceWidth, deviceHeight, format, rate);

    SDL_UnlockMutex(Android_ActivityMutex);
}

SDL_bool waiting_SDL_WINDOWEVENT_RESIZED = SDL_FALSE;
/* Resize */
JNIEXPORT void JNICALL SDL_JAVA_INTERFACE(onNativeResize)(
                                    JNIEnv *env, jclass jcls)
{
    SDL_LockMutex(Android_ActivityMutex);

    if (Android_Window)
    {
        Android_SendResize(Android_Window);
    }

    SDL_UnlockMutex(Android_ActivityMutex);
}

JNIEXPORT void JNICALL SDL_JAVA_INTERFACE(onNativeOrientationChanged)(
                                    JNIEnv *env, jclass jcls,
                                    jint orientation)
{
    SDL_LockMutex(Android_ActivityMutex);

    displayOrientation = (SDL_DisplayOrientation)orientation;

    if (Android_Window)
    {
        SDL_VideoDisplay *display = SDL_GetDisplay(0);
        SDL_SendDisplayEvent(display, SDL_DISPLAYEVENT_ORIENTATION, orientation);
    }

    SDL_UnlockMutex(Android_ActivityMutex);
}

JNIEXPORT void JNICALL SDL_JAVA_INTERFACE(nativeAddTouch)(
        JNIEnv* env, jclass cls,
        jint touchId, jstring name)
{
    const char *utfname = (*env)->GetStringUTFChars(env, name, NULL);

    SDL_AddTouch((SDL_TouchID) touchId, SDL_TOUCH_DEVICE_DIRECT, utfname);

    (*env)->ReleaseStringUTFChars(env, name, utfname);
}

JNIEXPORT void JNICALL SDL_JAVA_INTERFACE(nativePermissionResult)(
        JNIEnv* env, jclass cls,
        jint requestCode, jboolean result)
{
    bPermissionRequestResult = result;
    SDL_AtomicSet(&bPermissionRequestPending, SDL_FALSE);
}

/* ==================== JNI implementation of the screen recording feature ==================== */

/* Screen recording start callback */
JNIEXPORT void JNICALL SDL_JAVA_INTERFACE(nativeOnRecordingStarted)(
        JNIEnv *env, jclass jcls)
{
    SDL_Log("Native: Recording started");
}

/* Screen recording stop callback */
JNIEXPORT void JNICALL SDL_JAVA_INTERFACE(nativeOnRecordingStopped)(
        JNIEnv *env, jclass jcls,
        jstring filePath)
{
    const char *path = (*env)->GetStringUTFChars(env, filePath, NULL);
    SDL_Log("Native: Recording stopped, file: %s", path);
    
    /* Add your C++ layer processing logic here */
    /* For example: save the file path, notify the game layer that screen recording has stopped */
    
    (*env)->ReleaseStringUTFChars(env, filePath, path);
}

/* Screen recording error callback */
JNIEXPORT void JNICALL SDL_JAVA_INTERFACE(nativeOnRecordingError)(
        JNIEnv *env, jclass jcls,
        jstring error)
{
    const char *errMsg = (*env)->GetStringUTFChars(env, error, NULL);
    SDL_Log("Native: Recording error: %s", errMsg);
    
    /* Add your C++ layer processing logic here */
    /* For example: notify the game layer that a screen recording error occurred */
    
    (*env)->ReleaseStringUTFChars(env, error, errMsg);
}

extern IAPPurchaseCallback IAP_callback;
extern void* IAP_userdata;
extern int IAP_transaction_id;

/* alipay result callback */
JNIEXPORT void JNICALL SDL_JAVA_INTERFACE(nativeOnAlipayResult)(
        JNIEnv *env, jclass cls,
        jstring resultStatus, jstring resultInfo)
{
    const char* status = (*env)->GetStringUTFChars(env, resultStatus, NULL);
    const char* info = (*env)->GetStringUTFChars(env, resultInfo, NULL);

    SDL_Log("Native: =alipay result, status: %s, info: %s", status, info);
    
    int result = SDL_IAP_RESULT_FAIL;
    if (strcmp(status, "9000") == 0) {
        // Payment successful; notify the business layer.
        SDL_Log("{alipay}Payment successful; notify the business layer");
        result = SDL_IAP_RESULT_OK;

    } else if (strcmp(status, "6001") == 0) {
        // User canceled midway.
        SDL_Log("{alipay}User canceled midway");
        result = SDL_IAP_RESULT_CANCELED;

    } else {
        // Payment failed.
        SDL_Log("{alipay}Payment failed");
    }
    
    IAP_callback(result, info, IAP_transaction_id, "android.jws", IAP_userdata);

    (*env)->ReleaseStringUTFChars(env, resultStatus, status);
    (*env)->ReleaseStringUTFChars(env, resultInfo, info);
}

/* Paddown */
JNIEXPORT jint JNICALL SDL_JAVA_CONTROLLER_INTERFACE(onNativePadDown)(
                                    JNIEnv *env, jclass jcls,
                                    jint device_id, jint keycode)
{
    return Android_OnPadDown(device_id, keycode);
}

/* Padup */
JNIEXPORT jint JNICALL SDL_JAVA_CONTROLLER_INTERFACE(onNativePadUp)(
                                    JNIEnv *env, jclass jcls,
                                    jint device_id, jint keycode)
{
    return Android_OnPadUp(device_id, keycode);
}

/* Joy */
JNIEXPORT void JNICALL SDL_JAVA_CONTROLLER_INTERFACE(onNativeJoy)(
                                    JNIEnv *env, jclass jcls,
                                    jint device_id, jint axis, jfloat value)
{
    Android_OnJoy(device_id, axis, value);
}

/* POV Hat */
JNIEXPORT void JNICALL SDL_JAVA_CONTROLLER_INTERFACE(onNativeHat)(
                                    JNIEnv *env, jclass jcls,
                                    jint device_id, jint hat_id, jint x, jint y)
{
    Android_OnHat(device_id, hat_id, x, y);
}


JNIEXPORT jint JNICALL SDL_JAVA_CONTROLLER_INTERFACE(nativeAddJoystick)(
                                    JNIEnv *env, jclass jcls,
                                    jint device_id, jstring device_name, jstring device_desc,
                                    jint vendor_id, jint product_id, jboolean is_accelerometer,
                                    jint button_mask, jint naxes, jint nhats, jint nballs)
{
    int retval;
    const char *name = (*env)->GetStringUTFChars(env, device_name, NULL);
    const char *desc = (*env)->GetStringUTFChars(env, device_desc, NULL);

    retval = Android_AddJoystick(device_id, name, desc, vendor_id, product_id, is_accelerometer ? SDL_TRUE : SDL_FALSE, button_mask, naxes, nhats, nballs);

    (*env)->ReleaseStringUTFChars(env, device_name, name);
    (*env)->ReleaseStringUTFChars(env, device_desc, desc);

    return retval;
}

JNIEXPORT jint JNICALL SDL_JAVA_CONTROLLER_INTERFACE(nativeRemoveJoystick)(
                                    JNIEnv *env, jclass jcls,
                                    jint device_id)
{
    return Android_RemoveJoystick(device_id);
}

JNIEXPORT jint JNICALL SDL_JAVA_CONTROLLER_INTERFACE(nativeAddHaptic)(
    JNIEnv *env, jclass jcls, jint device_id, jstring device_name)
{
    int retval;
    const char *name = (*env)->GetStringUTFChars(env, device_name, NULL);

    retval = Android_AddHaptic(device_id, name);

    (*env)->ReleaseStringUTFChars(env, device_name, name);

    return retval;
}

JNIEXPORT jint JNICALL SDL_JAVA_CONTROLLER_INTERFACE(nativeRemoveHaptic)(
    JNIEnv *env, jclass jcls, jint device_id)
{
    return Android_RemoveHaptic(device_id);
}

/* Called from surfaceCreated() */
JNIEXPORT void JNICALL SDL_JAVA_INTERFACE(onNativeSurfaceCreated)(JNIEnv *env, jclass jcls)
{
    SDL_LockMutex(Android_ActivityMutex);

    if (Android_Window)
    {
        SDL_WindowData *data = (SDL_WindowData *) Android_Window->driverdata;

        data->native_window = Android_JNI_GetNativeWindow();
        if (data->native_window == NULL) {
            SDL_SetError("Could not fetch native window from UI thread");
        }
    }

    SDL_UnlockMutex(Android_ActivityMutex);
}

/* Called from surfaceChanged() */
JNIEXPORT void JNICALL SDL_JAVA_INTERFACE(onNativeSurfaceChanged)(JNIEnv *env, jclass jcls)
{
    SDL_LockMutex(Android_ActivityMutex);

    if (Android_Window)
    {
        SDL_VideoDevice *_this = SDL_GetVideoDevice();
        SDL_WindowData  *data  = (SDL_WindowData *) Android_Window->driverdata;

        /* If the surface has been previously destroyed by onNativeSurfaceDestroyed, recreate it here */
        if (data->egl_surface == EGL_NO_SURFACE) {
            data->egl_surface = SDL_EGL_CreateSurface(_this, (NativeWindowType) data->native_window);
        }

        /* GL Context handling is done in the event loop because this function is run from the Java thread */
    }
    SDL_background = SDL_FALSE;
    waiting_SDL_WINDOWEVENT_RESIZED = SDL_FALSE;

    SDL_UnlockMutex(Android_ActivityMutex);
}

/* Called from surfaceDestroyed() */
JNIEXPORT void JNICALL SDL_JAVA_INTERFACE(onNativeSurfaceDestroyed)(JNIEnv *env, jclass jcls)
{
    int nb_attempt = 50;

retry:

    SDL_LockMutex(Android_ActivityMutex);

    if (Android_Window)
    {
        SDL_VideoDevice *_this = SDL_GetVideoDevice();
        SDL_WindowData  *data  = (SDL_WindowData *) Android_Window->driverdata;

        /* Wait for Main thread being paused and context un-activated to release 'egl_surface' */
        if (! data->backup_done) {
            nb_attempt -= 1;
            if (nb_attempt == 0) {
                SDL_SetError("Try to release egl_surface with context probably still active");
            } else {
                SDL_UnlockMutex(Android_ActivityMutex);
                SDL_Delay(10);
                goto retry;
            }
        }

        if (data->egl_surface != EGL_NO_SURFACE) {
            SDL_EGL_DestroySurface(_this, data->egl_surface);
            data->egl_surface = EGL_NO_SURFACE;
        }

        if (data->native_window) {
            ANativeWindow_release(data->native_window);
            data->native_window = NULL;
        }

        /* GL Context handling is done in the event loop because this function is run from the Java thread */
    }

    SDL_UnlockMutex(Android_ActivityMutex);
}

/* Keydown */
JNIEXPORT void JNICALL SDL_JAVA_INTERFACE(onNativeKeyDown)(
                                    JNIEnv *env, jclass jcls,
                                    jint keycode)
{
    Android_OnKeyDown(keycode);
}

/* Keyup */
JNIEXPORT void JNICALL SDL_JAVA_INTERFACE(onNativeKeyUp)(
                                    JNIEnv *env, jclass jcls,
                                    jint keycode)
{
    Android_OnKeyUp(keycode);
}

/* Virtual keyboard return key might stop text input */
JNIEXPORT jboolean JNICALL SDL_JAVA_INTERFACE(onNativeSoftReturnKey)(
                                    JNIEnv *env, jclass jcls)
{
    if (SDL_GetHintBoolean(SDL_HINT_RETURN_KEY_HIDES_IME, SDL_FALSE)) {
        SDL_StopTextInput();
        return JNI_TRUE;
    }
    return JNI_FALSE;
}

/* Keyboard Focus Lost */
JNIEXPORT void JNICALL SDL_JAVA_INTERFACE(onNativeKeyboardFocusLost)(
                                    JNIEnv *env, jclass jcls)
{
    /* Calling SDL_StopTextInput will take care of hiding the keyboard and cleaning up the DummyText widget */
    SDL_StopTextInput();
}

extern int ScreenKeyboardHeight;

/* Keyboard Shown or Hidden */
JNIEXPORT void JNICALL SDL_JAVA_INTERFACE(onNativeKeyboardHeightChanged)(
                                    JNIEnv *env, jclass jcls, jint height)
{
    SDL_Log("{dbg_keyboard}onNativeKeyboardHeightChanged, height: %i", height);
    ScreenKeyboardHeight = height;
    SDL_SendKeyboardKey(SDL_PRESSED, SDL_SCANCODE_NUMLOCKCLEAR);
}

/* Touch */
JNIEXPORT void JNICALL SDL_JAVA_INTERFACE(onNativeTouch)(
                                    JNIEnv *env, jclass jcls,
                                    jint touch_device_id_in, jint pointer_finger_id_in,
                                    jint action, jfloat x, jfloat y, jfloat p)
{
    SDL_LockMutex(Android_ActivityMutex);

    Android_OnTouch(Android_Window, touch_device_id_in, pointer_finger_id_in, action, x, y, p);

    SDL_UnlockMutex(Android_ActivityMutex);
}

/* Mouse */
JNIEXPORT void JNICALL SDL_JAVA_INTERFACE(onNativeMouse)(
                                    JNIEnv *env, jclass jcls,
                                    jint button, jint action, jfloat x, jfloat y, jboolean relative)
{
    SDL_LockMutex(Android_ActivityMutex);

    Android_OnMouse(Android_Window, button, action, x, y, relative);

    SDL_UnlockMutex(Android_ActivityMutex);
}

/* Accelerometer */
JNIEXPORT void JNICALL SDL_JAVA_INTERFACE(onNativeAccel)(
                                    JNIEnv *env, jclass jcls,
                                    jfloat x, jfloat y, jfloat z)
{
    fLastAccelerometer[0] = x;
    fLastAccelerometer[1] = y;
    fLastAccelerometer[2] = z;
    bHasNewData = SDL_TRUE;
}

/* Clipboard */
JNIEXPORT void JNICALL SDL_JAVA_INTERFACE(onNativeClipboardChanged)(
                                    JNIEnv *env, jclass jcls)
{
    SDL_SendClipboardUpdate();
}

/* Low memory */
JNIEXPORT void JNICALL SDL_JAVA_INTERFACE(nativeLowMemory)(
                                    JNIEnv *env, jclass cls)
{
    SDL_SendAppEvent(SDL_APP_LOWMEMORY);
}

/* Send Quit event to "SDLThread" thread */
JNIEXPORT void JNICALL SDL_JAVA_INTERFACE(nativeSendQuit)(
                                    JNIEnv *env, jclass cls)
{
    /* Discard previous events. The user should have handled state storage
     * in SDL_APP_WILLENTERBACKGROUND. After nativeSendQuit() is called, no
     * events other than SDL_QUIT and SDL_APP_TERMINATING should fire */
    SDL_FlushEvents(SDL_FIRSTEVENT, SDL_LASTEVENT);
    /* Inject a SDL_QUIT event */
    SDL_SendQuit();
    SDL_SendAppEvent(SDL_APP_TERMINATING);
    /* Robustness: clear any pending Pause */
    while (SDL_SemTryWait(Android_PauseSem) == 0) {
        /* empty */
    }
    /* Resume the event loop so that the app can catch SDL_QUIT which
     * should now be the top event in the event queue. */
    SDL_SemPost(Android_ResumeSem);
}

/* Activity ends */
JNIEXPORT void JNICALL SDL_JAVA_INTERFACE(nativeQuit)(
                                    JNIEnv *env, jclass cls)
{
    const char *str;

    if (Android_ActivityMutex) {
        SDL_DestroyMutex(Android_ActivityMutex);
        Android_ActivityMutex = NULL;
    }

    if (Android_PauseSem) {
        SDL_DestroySemaphore(Android_PauseSem);
        Android_PauseSem = NULL;
    }

    if (Android_ResumeSem) {
        SDL_DestroySemaphore(Android_ResumeSem);
        Android_ResumeSem = NULL;
    }

    str = SDL_GetError();
    if (str && str[0]) {
        __android_log_print(ANDROID_LOG_ERROR, "SDL", "SDLActivity thread ends (error=%s)", str);
    } else {
        __android_log_print(ANDROID_LOG_VERBOSE, "SDL", "SDLActivity thread ends");
    }
}

/* Pause */
JNIEXPORT void JNICALL SDL_JAVA_INTERFACE(nativePause)(
                                    JNIEnv *env, jclass cls)
{
    __android_log_print(ANDROID_LOG_VERBOSE, "SDL", "nativePause()");

    SDL_LockMutex(Android_ActivityMutex);
    if (Android_Window) {
        Android_Window->is_emergency_pause = SDL_TRUE;
    }
    SDL_background = SDL_TRUE;
    SDL_UnlockMutex(Android_ActivityMutex);

    /* Signal the pause semaphore so the event loop knows to pause and (optionally) block itself.
     * Sometimes 2 pauses can be queued (eg pause/resume/pause), so it's always increased. */
    SDL_SemPost(Android_PauseSem);
}

/* Resume */
JNIEXPORT void JNICALL SDL_JAVA_INTERFACE(nativeResume)(
                                    JNIEnv *env, jclass cls)
{
    __android_log_print(ANDROID_LOG_VERBOSE, "SDL", "nativeResume()");

    /* Signal the resume semaphore so the event loop knows to resume and restore the GL Context
     * We can't restore the GL Context here because it needs to be done on the SDL main thread
     * and this function will be called from the Java thread instead.
     */
    SDL_SemPost(Android_ResumeSem);

    // some scene, has  nativeResum, and no nativeFocusChanged(hasFocus=true)
    SDL_Log("nativeResume, SDL_background: %s, execute SDL_background = SDL_FALSE", SDL_background? "true": "false");
    SDL_background = SDL_FALSE;
}

JNIEXPORT void JNICALL SDL_JAVA_INTERFACE(nativeFocusChanged)(
                                    JNIEnv *env, jclass cls, jboolean hasFocus)
{
    SDL_LockMutex(Android_ActivityMutex);

    SDL_Log("nativeFocusChanged, hasFocus: %s, SDL_background: %s, Android_Window: %p", hasFocus? "true": "false", SDL_background? "true": "false", Android_Window);
    if (Android_Window) {
        __android_log_print(ANDROID_LOG_VERBOSE, "SDL", "nativeFocusChanged()");
        SDL_SendWindowEvent(Android_Window, (hasFocus ? SDL_WINDOWEVENT_FOCUS_GAINED : SDL_WINDOWEVENT_FOCUS_LOST), 0, 0);

        SDL_WindowData  *data  = (SDL_WindowData *) Android_Window->driverdata;
        if (data->egl_surface != EGL_NO_SURFACE && hasFocus) {
            // SDL_Log("nativeFocusChanged, SDL_background: %s, execute SDL_background = SDL_FALSE", SDL_background? "true": "false");
            // SDL_background = SDL_FALSE;
        }
    }
    if (hasFocus) {
        // ---on hvm(android5.1) press power button, popup power panal
        // V/SDL: onWindowFocusChanged(): false
        // I/SDL/APP: nativeFocusChanged, hasFocus: false, SDL_background: false, Android_Window: 0xb7bacdf8
        // V/SDL: nativeFocusChanged()
        // V/SDL: nativePause()
        // I/SDL/APP: handle_window_event, MINIMIZED
        // I/SDL/APP: handle_app_event, SDL_APP_WILLENTERBACKGROUND
        // I/SDL/APP: handle_app_event, SDL_APP_DIDENTERBACKGROUND

        // ---close power panel
        // V/SDL: onWindowFocusChanged(): true
        // V/SDL: nativeResume()
        // I/SDL/APP: nativeFocusChanged, hasFocus: true, SDL_background: true, Android_Window: 0xb7bacdf8

        // ===
        // during it, execute nativePause and result to SDL_background=true, but no surfaceChanged(), so require to set SDL_background to false.
        SDL_Log("nativeFocusChanged, SDL_background: %s, execute SDL_background = SDL_FALSE", SDL_background? "true": "false");
        SDL_background = SDL_FALSE;
    }

    SDL_UnlockMutex(Android_ActivityMutex);
}

JNIEXPORT void JNICALL SDL_JAVA_INTERFACE_INPUT_CONNECTION(nativeCommitText)(
                                    JNIEnv *env, jclass cls,
                                    jstring text, jint newCursorPosition)
{
    const char *utftext = (*env)->GetStringUTFChars(env, text, NULL);

    SDL_SendKeyboardText(utftext);

    (*env)->ReleaseStringUTFChars(env, text, utftext);
}

JNIEXPORT void JNICALL SDL_JAVA_INTERFACE_INPUT_CONNECTION(nativeGenerateScancodeForUnichar)(
                                    JNIEnv *env, jclass cls,
                                    jchar chUnicode)
{
    SDL_Scancode code = SDL_SCANCODE_UNKNOWN;
    uint16_t mod = 0;

    /* We do not care about bigger than 127. */
    if (chUnicode < 127) {
        AndroidKeyInfo info = unicharToAndroidKeyInfoTable[chUnicode];
        code = info.code;
        mod = info.mod;
    }

    if (mod & KMOD_SHIFT) {
        /* If character uses shift, press shift down */
        SDL_SendKeyboardKey(SDL_PRESSED, SDL_SCANCODE_LSHIFT);
    }

    /* send a keydown and keyup even for the character */
    SDL_SendKeyboardKey(SDL_PRESSED, code);
    SDL_SendKeyboardKey(SDL_RELEASED, code);

    if (mod & KMOD_SHIFT) {
        /* If character uses shift, press shift back up */
        SDL_SendKeyboardKey(SDL_RELEASED, SDL_SCANCODE_LSHIFT);
    }
}

JNIEXPORT void JNICALL SDL_JAVA_INTERFACE_INPUT_CONNECTION(nativeSetComposingText)(
                                    JNIEnv *env, jclass cls,
                                    jstring text, jint newCursorPosition)
{
    const char *utftext = (*env)->GetStringUTFChars(env, text, NULL);

    SDL_SendEditingText(utftext, 0, 0);

    (*env)->ReleaseStringUTFChars(env, text, utftext);
}

JNIEXPORT jstring JNICALL SDL_JAVA_INTERFACE(nativeGetHint)(
                                    JNIEnv *env, jclass cls,
                                    jstring name)
{
    const char *utfname = (*env)->GetStringUTFChars(env, name, NULL);
    const char *hint = SDL_GetHint(utfname);

    jstring result = (*env)->NewStringUTF(env, hint);
    (*env)->ReleaseStringUTFChars(env, name, utfname);

    return result;
}

JNIEXPORT void JNICALL SDL_JAVA_INTERFACE(nativeSetenv)(
                                    JNIEnv *env, jclass cls,
                                    jstring name, jstring value)
{
    const char *utfname = (*env)->GetStringUTFChars(env, name, NULL);
    const char *utfvalue = (*env)->GetStringUTFChars(env, value, NULL);

    SDL_setenv(utfname, utfvalue, 1);

    (*env)->ReleaseStringUTFChars(env, name, utfname);
    (*env)->ReleaseStringUTFChars(env, value, utfvalue);

}

/*******************************************************************************
             Functions called by SDL into Java
*******************************************************************************/

static SDL_atomic_t s_active;
struct LocalReferenceHolder
{
    JNIEnv *m_env;
    const char *m_func;
};

static struct LocalReferenceHolder LocalReferenceHolder_Setup(const char *func)
{
    struct LocalReferenceHolder refholder;
    refholder.m_env = NULL;
    refholder.m_func = func;
#ifdef DEBUG_JNI
    SDL_Log("Entering function %s", func);
#endif
    return refholder;
}

static SDL_bool LocalReferenceHolder_Init(struct LocalReferenceHolder *refholder, JNIEnv *env)
{
    const int capacity = 16;
    if ((*env)->PushLocalFrame(env, capacity) < 0) {
        SDL_SetError("Failed to allocate enough JVM local references");
        return SDL_FALSE;
    }
    SDL_AtomicIncRef(&s_active);
    refholder->m_env = env;
    return SDL_TRUE;
}

static void LocalReferenceHolder_Cleanup(struct LocalReferenceHolder *refholder)
{
#ifdef DEBUG_JNI
    SDL_Log("Leaving function %s", refholder->m_func);
#endif
    if (refholder->m_env) {
        JNIEnv *env = refholder->m_env;
        (*env)->PopLocalFrame(env, NULL);
        SDL_AtomicDecRef(&s_active);
    }
}

ANativeWindow* Android_JNI_GetNativeWindow(void)
{
    ANativeWindow *anw = NULL;
    jobject s;
    JNIEnv *env = Android_JNI_GetEnv();

    s = (*env)->CallStaticObjectMethod(env, mActivityClass, midGetNativeSurface);
    if (s) {
        anw = ANativeWindow_fromSurface(env, s);
        (*env)->DeleteLocalRef(env, s);
    }

    return anw;
}

void Android_JNI_SetSurfaceViewFormat(int format)
{
    JNIEnv *env = Android_JNI_GetEnv();
    int new_format = 0;

    /* Format from android/native_window.h,
     * convert to temporary arbitrary values,
     * then to java PixelFormat */
    if (format == WINDOW_FORMAT_RGBA_8888) {
        new_format = 1;
    } else if (format == WINDOW_FORMAT_RGBX_8888) {
        new_format = 2;
    } else if (format == WINDOW_FORMAT_RGB_565) {
        /* Default */
        new_format = 0;
    }

    (*env)->CallStaticVoidMethod(env, mActivityClass, midSetSurfaceViewFormat, new_format);
}

void Android_JNI_SetActivityTitle(const char *title)
{
    JNIEnv *env = Android_JNI_GetEnv();

    jstring jtitle = (*env)->NewStringUTF(env, title);
    (*env)->CallStaticBooleanMethod(env, mActivityClass, midSetActivityTitle, jtitle);
    (*env)->DeleteLocalRef(env, jtitle);
}

void Android_JNI_SetWindowStyle(SDL_bool fullscreen)
{
    JNIEnv *env = Android_JNI_GetEnv();
    (*env)->CallStaticVoidMethod(env, mActivityClass, midSetWindowStyle, fullscreen ? 1 : 0);
}

void Android_JNI_SetOrientation(int w, int h, int resizable, const char *hint)
{
    JNIEnv *env = Android_JNI_GetEnv();

    jstring jhint = (*env)->NewStringUTF(env, (hint ? hint : ""));
    (*env)->CallStaticVoidMethod(env, mActivityClass, midSetOrientation, w, h, (resizable? 1 : 0), jhint);
    (*env)->DeleteLocalRef(env, jhint);
}

void Android_JNI_MinizeWindow(void)
{
    JNIEnv *env = Android_JNI_GetEnv();
    (*env)->CallStaticVoidMethod(env, mActivityClass, midMinimizeWindow);
}

SDL_bool Android_JNI_ShouldMinimizeOnFocusLoss(void)
{
    JNIEnv *env = Android_JNI_GetEnv();
    return (*env)->CallStaticBooleanMethod(env, mActivityClass, midShouldMinimizeOnFocusLoss);
}

SDL_bool Android_JNI_GetAccelerometerValues(float values[3])
{
    int i;
    SDL_bool retval = SDL_FALSE;

    if (bHasNewData) {
        for (i = 0; i < 3; ++i) {
            values[i] = fLastAccelerometer[i];
        }
        bHasNewData = SDL_FALSE;
        retval = SDL_TRUE;
    }

    return retval;
}

/*
 * Audio support
 */
static int audioBufferFormat = 0;
static jobject audioBuffer = NULL;
static void *audioBufferPinned = NULL;
static int captureBufferFormat = 0;
static jobject captureBuffer = NULL;

int Android_JNI_OpenAudioDevice(int iscapture, SDL_AudioSpec *spec)
{
    int audioformat;
    jobject jbufobj = NULL;
    jobject result;
    int *resultElements;
    jboolean isCopy;

    JNIEnv *env = Android_JNI_GetEnv();

    switch (spec->format) {
    case AUDIO_U8:
        audioformat = ENCODING_PCM_8BIT;
        break;
    case AUDIO_S16:
        audioformat = ENCODING_PCM_16BIT;
        break;
    case AUDIO_F32:
        audioformat = ENCODING_PCM_FLOAT;
        break;
    default:
        return SDL_SetError("Unsupported audio format: 0x%x", spec->format);
    }

    if (iscapture) {
        __android_log_print(ANDROID_LOG_VERBOSE, "SDL", "SDL audio: opening device for capture");
        result = (*env)->CallStaticObjectMethod(env, mAudioManagerClass, midCaptureOpen, spec->freq, audioformat, spec->channels, spec->samples);
    } else {
        __android_log_print(ANDROID_LOG_VERBOSE, "SDL", "SDL audio: opening device for output");
        result = (*env)->CallStaticObjectMethod(env, mAudioManagerClass, midAudioOpen, spec->freq, audioformat, spec->channels, spec->samples);
    }
    if (result == NULL) {
        /* Error during audio initialization, error printed from Java */
        return SDL_SetError("Java-side initialization failed");
    }

    if ((*env)->GetArrayLength(env, (jintArray)result) != 4) {
        return SDL_SetError("Unexpected results from Java, expected 4, got %d", (*env)->GetArrayLength(env, (jintArray)result));
    }
    isCopy = JNI_FALSE;
    resultElements = (*env)->GetIntArrayElements(env, (jintArray)result, &isCopy);
    spec->freq = resultElements[0];
    audioformat = resultElements[1];
    switch (audioformat) {
    case ENCODING_PCM_8BIT:
        spec->format = AUDIO_U8;
        break;
    case ENCODING_PCM_16BIT:
        spec->format = AUDIO_S16;
        break;
    case ENCODING_PCM_FLOAT:
        spec->format = AUDIO_F32;
        break;
    default:
        return SDL_SetError("Unexpected audio format from Java: %d\n", audioformat);
    }
    spec->channels = resultElements[2];
    spec->samples = resultElements[3];
    (*env)->ReleaseIntArrayElements(env, (jintArray)result, resultElements, JNI_ABORT);
    (*env)->DeleteLocalRef(env, result);

    /* Allocating the audio buffer from the Java side and passing it as the return value for audioInit no longer works on
     * Android >= 4.2 due to a "stale global reference" error. So now we allocate this buffer directly from this side. */
    switch (audioformat) {
    case ENCODING_PCM_8BIT:
        {
            jbyteArray audioBufferLocal = (*env)->NewByteArray(env, spec->samples * spec->channels);
            if (audioBufferLocal) {
                jbufobj = (*env)->NewGlobalRef(env, audioBufferLocal);
                (*env)->DeleteLocalRef(env, audioBufferLocal);
            }
        }
        break;
    case ENCODING_PCM_16BIT:
        {
            jshortArray audioBufferLocal = (*env)->NewShortArray(env, spec->samples * spec->channels);
            if (audioBufferLocal) {
                jbufobj = (*env)->NewGlobalRef(env, audioBufferLocal);
                (*env)->DeleteLocalRef(env, audioBufferLocal);
            }
        }
        break;
    case ENCODING_PCM_FLOAT:
        {
            jfloatArray audioBufferLocal = (*env)->NewFloatArray(env, spec->samples * spec->channels);
            if (audioBufferLocal) {
                jbufobj = (*env)->NewGlobalRef(env, audioBufferLocal);
                (*env)->DeleteLocalRef(env, audioBufferLocal);
            }
        }
        break;
    default:
        return SDL_SetError("Unexpected audio format from Java: %d\n", audioformat);
    }

    if (jbufobj == NULL) {
        __android_log_print(ANDROID_LOG_WARN, "SDL", "SDL audio: could not allocate an audio buffer");
        return SDL_OutOfMemory();
    }

    if (iscapture) {
        captureBufferFormat = audioformat;
        captureBuffer = jbufobj;
    } else {
        audioBufferFormat = audioformat;
        audioBuffer = jbufobj;
    }

    if (!iscapture) {
        isCopy = JNI_FALSE;

        switch (audioformat) {
        case ENCODING_PCM_8BIT:
            audioBufferPinned = (*env)->GetByteArrayElements(env, (jbyteArray)audioBuffer, &isCopy);
            break;
        case ENCODING_PCM_16BIT:
            audioBufferPinned = (*env)->GetShortArrayElements(env, (jshortArray)audioBuffer, &isCopy);
            break;
        case ENCODING_PCM_FLOAT:
            audioBufferPinned = (*env)->GetFloatArrayElements(env, (jfloatArray)audioBuffer, &isCopy);
            break;
        default:
            return SDL_SetError("Unexpected audio format from Java: %d\n", audioformat);
        }
    }
    return 0;
}

SDL_DisplayOrientation Android_JNI_GetDisplayOrientation(void)
{
    return displayOrientation;
}

int Android_JNI_GetDisplayDPI(float *ddpi, float *xdpi, float *ydpi)
{
    JNIEnv *env = Android_JNI_GetEnv();

    jobject jDisplayObj = (*env)->CallStaticObjectMethod(env, mActivityClass, midGetDisplayDPI);
    jclass jDisplayClass = (*env)->GetObjectClass(env, jDisplayObj);

    jfieldID fidXdpi = (*env)->GetFieldID(env, jDisplayClass, "xdpi", "F");
    jfieldID fidYdpi = (*env)->GetFieldID(env, jDisplayClass, "ydpi", "F");
    jfieldID fidDdpi = (*env)->GetFieldID(env, jDisplayClass, "densityDpi", "I");

    float nativeXdpi = (*env)->GetFloatField(env, jDisplayObj, fidXdpi);
    float nativeYdpi = (*env)->GetFloatField(env, jDisplayObj, fidYdpi);
    int nativeDdpi = (*env)->GetIntField(env, jDisplayObj, fidDdpi);


    (*env)->DeleteLocalRef(env, jDisplayObj);
    (*env)->DeleteLocalRef(env, jDisplayClass);

    if (ddpi) {
        *ddpi = (float)nativeDdpi;
    }
    if (xdpi) {
        *xdpi = nativeXdpi;
    }
    if (ydpi) {
        *ydpi = nativeYdpi;
    }

    return 0;
}

void * Android_JNI_GetAudioBuffer(void)
{
    return audioBufferPinned;
}

void Android_JNI_WriteAudioBuffer(void)
{
    JNIEnv *env = Android_JNI_GetEnv();

    switch (audioBufferFormat) {
    case ENCODING_PCM_8BIT:
        (*env)->ReleaseByteArrayElements(env, (jbyteArray)audioBuffer, (jbyte *)audioBufferPinned, JNI_COMMIT);
        (*env)->CallStaticVoidMethod(env, mAudioManagerClass, midAudioWriteByteBuffer, (jbyteArray)audioBuffer);
        break;
    case ENCODING_PCM_16BIT:
        (*env)->ReleaseShortArrayElements(env, (jshortArray)audioBuffer, (jshort *)audioBufferPinned, JNI_COMMIT);
        (*env)->CallStaticVoidMethod(env, mAudioManagerClass, midAudioWriteShortBuffer, (jshortArray)audioBuffer);
        break;
    case ENCODING_PCM_FLOAT:
        (*env)->ReleaseFloatArrayElements(env, (jfloatArray)audioBuffer, (jfloat *)audioBufferPinned, JNI_COMMIT);
        (*env)->CallStaticVoidMethod(env, mAudioManagerClass, midAudioWriteFloatBuffer, (jfloatArray)audioBuffer);
        break;
    default:
        __android_log_print(ANDROID_LOG_WARN, "SDL", "SDL audio: unhandled audio buffer format");
        break;
    }

    /* JNI_COMMIT means the changes are committed to the VM but the buffer remains pinned */
}

int Android_JNI_CaptureAudioBuffer(void *buffer, int buflen)
{
    JNIEnv *env = Android_JNI_GetEnv();
    jboolean isCopy = JNI_FALSE;
    jint br = -1;

    switch (captureBufferFormat) {
    case ENCODING_PCM_8BIT:
        SDL_assert((*env)->GetArrayLength(env, (jshortArray)captureBuffer) == buflen);
        br = (*env)->CallStaticIntMethod(env, mAudioManagerClass, midCaptureReadByteBuffer, (jbyteArray)captureBuffer, JNI_TRUE);
        if (br > 0) {
            jbyte *ptr = (*env)->GetByteArrayElements(env, (jbyteArray)captureBuffer, &isCopy);
            SDL_memcpy(buffer, ptr, br);
            (*env)->ReleaseByteArrayElements(env, (jbyteArray)captureBuffer, ptr, JNI_ABORT);
        }
        break;
    case ENCODING_PCM_16BIT:
        SDL_assert((*env)->GetArrayLength(env, (jshortArray)captureBuffer) == (buflen / sizeof(Sint16)));
        br = (*env)->CallStaticIntMethod(env, mAudioManagerClass, midCaptureReadShortBuffer, (jshortArray)captureBuffer, JNI_TRUE);
        if (br > 0) {
            jshort *ptr = (*env)->GetShortArrayElements(env, (jshortArray)captureBuffer, &isCopy);
            br *= sizeof(Sint16);
            SDL_memcpy(buffer, ptr, br);
            (*env)->ReleaseShortArrayElements(env, (jshortArray)captureBuffer, ptr, JNI_ABORT);
        }
        break;
    case ENCODING_PCM_FLOAT:
        SDL_assert((*env)->GetArrayLength(env, (jfloatArray)captureBuffer) == (buflen / sizeof(float)));
        br = (*env)->CallStaticIntMethod(env, mAudioManagerClass, midCaptureReadFloatBuffer, (jfloatArray)captureBuffer, JNI_TRUE);
        if (br > 0) {
            jfloat *ptr = (*env)->GetFloatArrayElements(env, (jfloatArray)captureBuffer, &isCopy);
            br *= sizeof(float);
            SDL_memcpy(buffer, ptr, br);
            (*env)->ReleaseFloatArrayElements(env, (jfloatArray)captureBuffer, ptr, JNI_ABORT);
        }
        break;
    default:
        __android_log_print(ANDROID_LOG_WARN, "SDL", "SDL audio: unhandled capture buffer format");
        break;
    }
    return br;
}

void Android_JNI_FlushCapturedAudio(void)
{
    JNIEnv *env = Android_JNI_GetEnv();
#if 0  /* !!! FIXME: this needs API 23, or it'll do blocking reads and never end. */
    switch (captureBufferFormat) {
    case ENCODING_PCM_8BIT:
        {
            const jint len = (*env)->GetArrayLength(env, (jbyteArray)captureBuffer);
            while ((*env)->CallStaticIntMethod(env, mActivityClass, midCaptureReadByteBuffer, (jbyteArray)captureBuffer, JNI_FALSE) == len) { /* spin */ }
        }
        break;
    case ENCODING_PCM_16BIT:
        {
            const jint len = (*env)->GetArrayLength(env, (jshortArray)captureBuffer);
            while ((*env)->CallStaticIntMethod(env, mActivityClass, midCaptureReadShortBuffer, (jshortArray)captureBuffer, JNI_FALSE) == len) { /* spin */ }
        }
        break;
    case ENCODING_PCM_FLOAT:
        {
            const jint len = (*env)->GetArrayLength(env, (jfloatArray)captureBuffer);
            while ((*env)->CallStaticIntMethod(env, mActivityClass, midCaptureReadFloatBuffer, (jfloatArray)captureBuffer, JNI_FALSE) == len) { /* spin */ }
        }
        break;
    default:
        __android_log_print(ANDROID_LOG_WARN, "SDL", "SDL audio: flushing unhandled capture buffer format");
        break;
    }
#else
    switch (captureBufferFormat) {
    case ENCODING_PCM_8BIT:
        (*env)->CallStaticIntMethod(env, mAudioManagerClass, midCaptureReadByteBuffer, (jbyteArray)captureBuffer, JNI_FALSE);
        break;
    case ENCODING_PCM_16BIT:
        (*env)->CallStaticIntMethod(env, mAudioManagerClass, midCaptureReadShortBuffer, (jshortArray)captureBuffer, JNI_FALSE);
        break;
    case ENCODING_PCM_FLOAT:
        (*env)->CallStaticIntMethod(env, mAudioManagerClass, midCaptureReadFloatBuffer, (jfloatArray)captureBuffer, JNI_FALSE);
        break;
    default:
        __android_log_print(ANDROID_LOG_WARN, "SDL", "SDL audio: flushing unhandled capture buffer format");
        break;
    }
#endif
}

void Android_JNI_CloseAudioDevice(const int iscapture)
{
    JNIEnv *env = Android_JNI_GetEnv();

    if (iscapture) {
        (*env)->CallStaticVoidMethod(env, mAudioManagerClass, midCaptureClose);
        if (captureBuffer) {
            (*env)->DeleteGlobalRef(env, captureBuffer);
            captureBuffer = NULL;
        }
    } else {
        (*env)->CallStaticVoidMethod(env, mAudioManagerClass, midAudioClose);
        if (audioBuffer) {
            (*env)->DeleteGlobalRef(env, audioBuffer);
            audioBuffer = NULL;
            audioBufferPinned = NULL;
        }
    }
}

void Android_JNI_AudioSetThreadPriority(int iscapture, int device_id)
{
    JNIEnv *env = Android_JNI_GetEnv();
    (*env)->CallStaticVoidMethod(env, mAudioManagerClass, midAudioSetThreadPriority, iscapture, device_id);
}

/* Test for an exception and call SDL_SetError with its detail if one occurs */
/* If the parameter silent is truthy then SDL_SetError() will not be called. */
static SDL_bool Android_JNI_ExceptionOccurred(SDL_bool silent)
{
    JNIEnv *env = Android_JNI_GetEnv();
    jthrowable exception;

    /* Detect mismatch LocalReferenceHolder_Init/Cleanup */
    SDL_assert(SDL_AtomicGet(&s_active) > 0);

    exception = (*env)->ExceptionOccurred(env);
    if (exception != NULL) {
        jmethodID mid;

        /* Until this happens most JNI operations have undefined behaviour */
        (*env)->ExceptionClear(env);

        if (!silent) {
            jclass exceptionClass = (*env)->GetObjectClass(env, exception);
            jclass classClass = (*env)->FindClass(env, "java/lang/Class");
            jstring exceptionName;
            const char *exceptionNameUTF8;
            jstring exceptionMessage;

            mid = (*env)->GetMethodID(env, classClass, "getName", "()Ljava/lang/String;");
            exceptionName = (jstring)(*env)->CallObjectMethod(env, exceptionClass, mid);
            exceptionNameUTF8 = (*env)->GetStringUTFChars(env, exceptionName, 0);

            mid = (*env)->GetMethodID(env, exceptionClass, "getMessage", "()Ljava/lang/String;");
            exceptionMessage = (jstring)(*env)->CallObjectMethod(env, exception, mid);

            if (exceptionMessage != NULL) {
                const char *exceptionMessageUTF8 = (*env)->GetStringUTFChars(env, exceptionMessage, 0);
                SDL_SetError("%s: %s", exceptionNameUTF8, exceptionMessageUTF8);
                (*env)->ReleaseStringUTFChars(env, exceptionMessage, exceptionMessageUTF8);
            } else {
                SDL_SetError("%s", exceptionNameUTF8);
            }

            (*env)->ReleaseStringUTFChars(env, exceptionName, exceptionNameUTF8);
        }

        return SDL_TRUE;
    }

    return SDL_FALSE;
}

static int Internal_Android_JNI_FileOpen(SDL_RWops *ctx)
{
    struct LocalReferenceHolder refs = LocalReferenceHolder_Setup(__FUNCTION__);

    int result = 0;

    jmethodID mid;
    jobject context;
    jobject assetManager;
    jobject inputStream;
    jclass channels;
    jobject readableByteChannel;
    jstring fileNameJString;
    jobject fd;
    jclass fdCls;
    jfieldID descriptor;

    JNIEnv *env = Android_JNI_GetEnv();
    if (!LocalReferenceHolder_Init(&refs, env)) {
        goto failure;
    }

    fileNameJString = (jstring)ctx->hidden.androidio.fileNameRef;
    ctx->hidden.androidio.position = 0;

    /* context = SDLActivity.getContext(); */
    context = (*env)->CallStaticObjectMethod(env, mActivityClass, midGetContext);

    /* assetManager = context.getAssets(); */
    mid = (*env)->GetMethodID(env, (*env)->GetObjectClass(env, context),
            "getAssets", "()Landroid/content/res/AssetManager;");
    assetManager = (*env)->CallObjectMethod(env, context, mid);

    /* First let's try opening the file to obtain an AssetFileDescriptor.
    * This method reads the files directly from the APKs using standard *nix calls
    */
    mid = (*env)->GetMethodID(env, (*env)->GetObjectClass(env, assetManager), "openFd", "(Ljava/lang/String;)Landroid/content/res/AssetFileDescriptor;");
    inputStream = (*env)->CallObjectMethod(env, assetManager, mid, fileNameJString);
    if (Android_JNI_ExceptionOccurred(SDL_TRUE)) {
        goto fallback;
    }

    mid = (*env)->GetMethodID(env, (*env)->GetObjectClass(env, inputStream), "getStartOffset", "()J");
    ctx->hidden.androidio.offset = (long)(*env)->CallLongMethod(env, inputStream, mid);
    if (Android_JNI_ExceptionOccurred(SDL_TRUE)) {
        goto fallback;
    }

    mid = (*env)->GetMethodID(env, (*env)->GetObjectClass(env, inputStream), "getDeclaredLength", "()J");
    ctx->hidden.androidio.size = (long)(*env)->CallLongMethod(env, inputStream, mid);
    if (Android_JNI_ExceptionOccurred(SDL_TRUE)) {
        goto fallback;
    }

    mid = (*env)->GetMethodID(env, (*env)->GetObjectClass(env, inputStream), "getFileDescriptor", "()Ljava/io/FileDescriptor;");
    fd = (*env)->CallObjectMethod(env, inputStream, mid);
    fdCls = (*env)->GetObjectClass(env, fd);
    descriptor = (*env)->GetFieldID(env, fdCls, "descriptor", "I");
    ctx->hidden.androidio.fd = (*env)->GetIntField(env, fd, descriptor);
    ctx->hidden.androidio.assetFileDescriptorRef = (*env)->NewGlobalRef(env, inputStream);

    /* Seek to the correct offset in the file. */
    lseek(ctx->hidden.androidio.fd, (off_t)ctx->hidden.androidio.offset, SEEK_SET);

    if (0) {
fallback:
        /* Disabled log message because of spam on the Nexus 7 */
        /* __android_log_print(ANDROID_LOG_DEBUG, "SDL", "Falling back to legacy InputStream method for opening file"); */

        /* Try the old method using InputStream */
        ctx->hidden.androidio.assetFileDescriptorRef = NULL;

        /* inputStream = assetManager.open(<filename>); */
        mid = (*env)->GetMethodID(env, (*env)->GetObjectClass(env, assetManager),
                "open", "(Ljava/lang/String;I)Ljava/io/InputStream;");
        inputStream = (*env)->CallObjectMethod(env, assetManager, mid, fileNameJString, 1 /* ACCESS_RANDOM */);
        if (Android_JNI_ExceptionOccurred(SDL_FALSE)) {
            /* Try fallback to APK expansion files */
            inputStream = (*env)->CallStaticObjectMethod(env, mActivityClass, midOpenAPKExpansionInputStream, fileNameJString);

            /* Exception is checked first because it always needs to be cleared.
             * If no exception occurred then the last SDL error message is kept.
             */
            if (Android_JNI_ExceptionOccurred(SDL_FALSE) || !inputStream) {
                goto failure;
            }
        }

        ctx->hidden.androidio.inputStreamRef = (*env)->NewGlobalRef(env, inputStream);

        /* Despite all the visible documentation on [Asset]InputStream claiming
         * that the .available() method is not guaranteed to return the entire file
         * size, comments in <sdk>/samples/<ver>/ApiDemos/src/com/example/ ...
         * android/apis/content/ReadAsset.java imply that Android's
         * AssetInputStream.available() /will/ always return the total file size
        */

        /* size = inputStream.available(); */
        mid = (*env)->GetMethodID(env, (*env)->GetObjectClass(env, inputStream),
                "available", "()I");
        ctx->hidden.androidio.size = (long)(*env)->CallIntMethod(env, inputStream, mid);
        if (Android_JNI_ExceptionOccurred(SDL_FALSE)) {
            goto failure;
        }

        /* readableByteChannel = Channels.newChannel(inputStream); */
        channels = (*env)->FindClass(env, "java/nio/channels/Channels");
        mid = (*env)->GetStaticMethodID(env, channels,
                "newChannel",
                "(Ljava/io/InputStream;)Ljava/nio/channels/ReadableByteChannel;");
        readableByteChannel = (*env)->CallStaticObjectMethod(
                env, channels, mid, inputStream);
        if (Android_JNI_ExceptionOccurred(SDL_FALSE)) {
            goto failure;
        }

        ctx->hidden.androidio.readableByteChannelRef =
            (*env)->NewGlobalRef(env, readableByteChannel);

        /* Store .read id for reading purposes */
        mid = (*env)->GetMethodID(env, (*env)->GetObjectClass(env, readableByteChannel),
                "read", "(Ljava/nio/ByteBuffer;)I");
        ctx->hidden.androidio.readMethod = mid;
    }

    if (0) {
failure:
        result = -1;

        (*env)->DeleteGlobalRef(env, (jobject)ctx->hidden.androidio.fileNameRef);

        if(ctx->hidden.androidio.inputStreamRef != NULL) {
            (*env)->DeleteGlobalRef(env, (jobject)ctx->hidden.androidio.inputStreamRef);
        }

        if(ctx->hidden.androidio.readableByteChannelRef != NULL) {
            (*env)->DeleteGlobalRef(env, (jobject)ctx->hidden.androidio.readableByteChannelRef);
        }

        if(ctx->hidden.androidio.assetFileDescriptorRef != NULL) {
            (*env)->DeleteGlobalRef(env, (jobject)ctx->hidden.androidio.assetFileDescriptorRef);
        }

    }

    LocalReferenceHolder_Cleanup(&refs);
    return result;
}

int Android_JNI_FileOpen(SDL_RWops *ctx,
        const char *fileName, const char *mode)
{
    struct LocalReferenceHolder refs = LocalReferenceHolder_Setup(__FUNCTION__);
    JNIEnv *env = Android_JNI_GetEnv();
    int retval;
    jstring fileNameJString;

    if (!LocalReferenceHolder_Init(&refs, env)) {
        LocalReferenceHolder_Cleanup(&refs);
        return -1;
    }

    if (!ctx) {
        LocalReferenceHolder_Cleanup(&refs);
        return -1;
    }

    fileNameJString = (*env)->NewStringUTF(env, fileName);
    ctx->hidden.androidio.fileNameRef = (*env)->NewGlobalRef(env, fileNameJString);
    ctx->hidden.androidio.inputStreamRef = NULL;
    ctx->hidden.androidio.readableByteChannelRef = NULL;
    ctx->hidden.androidio.readMethod = NULL;
    ctx->hidden.androidio.assetFileDescriptorRef = NULL;

    retval = Internal_Android_JNI_FileOpen(ctx);
    LocalReferenceHolder_Cleanup(&refs);
    return retval;
}

size_t Android_JNI_FileRead(SDL_RWops *ctx, void *buffer,
        size_t size, size_t maxnum)
{
    struct LocalReferenceHolder refs = LocalReferenceHolder_Setup(__FUNCTION__);

    if (ctx->hidden.androidio.assetFileDescriptorRef) {
        size_t bytesMax = size * maxnum;
        size_t result;
        if (ctx->hidden.androidio.size != -1 /* UNKNOWN_LENGTH */ && ctx->hidden.androidio.position + bytesMax > ctx->hidden.androidio.size) {
            bytesMax = ctx->hidden.androidio.size - ctx->hidden.androidio.position;
        }
        result = read(ctx->hidden.androidio.fd, buffer, bytesMax );
        if (result > 0) {
            ctx->hidden.androidio.position += result;
            LocalReferenceHolder_Cleanup(&refs);
            return result / size;
        }
        LocalReferenceHolder_Cleanup(&refs);
        return 0;
    } else {
        jlong bytesRemaining = (jlong) (size * maxnum);
        jlong bytesMax = (jlong) (ctx->hidden.androidio.size -  ctx->hidden.androidio.position);
        int bytesRead = 0;
        JNIEnv *env;
        jobject readableByteChannel;
        jmethodID readMethod;
        jobject byteBuffer;

        /* Don't read more bytes than those that remain in the file, otherwise we get an exception */
        if (bytesRemaining >  bytesMax) bytesRemaining = bytesMax;

        env = Android_JNI_GetEnv();
        if (!LocalReferenceHolder_Init(&refs, env)) {
            LocalReferenceHolder_Cleanup(&refs);
            return 0;
        }

        readableByteChannel = (jobject)ctx->hidden.androidio.readableByteChannelRef;
        readMethod = (jmethodID)ctx->hidden.androidio.readMethod;
        byteBuffer = (*env)->NewDirectByteBuffer(env, buffer, bytesRemaining);

        while (bytesRemaining > 0) {
            /* result = readableByteChannel.read(...); */
            int result = (*env)->CallIntMethod(env, readableByteChannel, readMethod, byteBuffer);

            if (Android_JNI_ExceptionOccurred(SDL_FALSE)) {
                LocalReferenceHolder_Cleanup(&refs);
                return 0;
            }

            if (result < 0) {
                break;
            }

            bytesRemaining -= result;
            bytesRead += result;
            ctx->hidden.androidio.position += result;
        }
        LocalReferenceHolder_Cleanup(&refs);
        return bytesRead / size;
    }
}

size_t Android_JNI_FileWrite(SDL_RWops *ctx, const void *buffer,
        size_t size, size_t num)
{
    SDL_SetError("Cannot write to Android package filesystem");
    return 0;
}

static int Internal_Android_JNI_FileClose(SDL_RWops *ctx, SDL_bool release)
{
    struct LocalReferenceHolder refs = LocalReferenceHolder_Setup(__FUNCTION__);

    int result = 0;
    JNIEnv *env = Android_JNI_GetEnv();

    if (!LocalReferenceHolder_Init(&refs, env)) {
        LocalReferenceHolder_Cleanup(&refs);
        return SDL_SetError("Failed to allocate enough JVM local references");
    }

    if (ctx) {
        if (release) {
            (*env)->DeleteGlobalRef(env, (jobject)ctx->hidden.androidio.fileNameRef);
        }

        if (ctx->hidden.androidio.assetFileDescriptorRef) {
            jobject inputStream = (jobject)ctx->hidden.androidio.assetFileDescriptorRef;
            jmethodID mid = (*env)->GetMethodID(env, (*env)->GetObjectClass(env, inputStream),
                    "close", "()V");
            (*env)->CallVoidMethod(env, inputStream, mid);
            (*env)->DeleteGlobalRef(env, (jobject)ctx->hidden.androidio.assetFileDescriptorRef);
            if (Android_JNI_ExceptionOccurred(SDL_FALSE)) {
                result = -1;
            }
        }
        else {
            jobject inputStream = (jobject)ctx->hidden.androidio.inputStreamRef;

            /* inputStream.close(); */
            jmethodID mid = (*env)->GetMethodID(env, (*env)->GetObjectClass(env, inputStream),
                    "close", "()V");
            (*env)->CallVoidMethod(env, inputStream, mid);
            (*env)->DeleteGlobalRef(env, (jobject)ctx->hidden.androidio.inputStreamRef);
            (*env)->DeleteGlobalRef(env, (jobject)ctx->hidden.androidio.readableByteChannelRef);
            if (Android_JNI_ExceptionOccurred(SDL_FALSE)) {
                result = -1;
            }
        }

        if (release) {
            SDL_FreeRW(ctx);
        }
    }

    LocalReferenceHolder_Cleanup(&refs);
    return result;
}


Sint64 Android_JNI_FileSize(SDL_RWops *ctx)
{
    return ctx->hidden.androidio.size;
}

Sint64 Android_JNI_FileSeek(SDL_RWops *ctx, Sint64 offset, int whence)
{
    if (ctx->hidden.androidio.assetFileDescriptorRef) {
        off_t ret;
        switch (whence) {
            case RW_SEEK_SET:
                if (ctx->hidden.androidio.size != -1 /* UNKNOWN_LENGTH */ && offset > ctx->hidden.androidio.size) offset = ctx->hidden.androidio.size;
                offset += ctx->hidden.androidio.offset;
                break;
            case RW_SEEK_CUR:
                offset += ctx->hidden.androidio.position;
                if (ctx->hidden.androidio.size != -1 /* UNKNOWN_LENGTH */ && offset > ctx->hidden.androidio.size) offset = ctx->hidden.androidio.size;
                offset += ctx->hidden.androidio.offset;
                break;
            case RW_SEEK_END:
                offset = ctx->hidden.androidio.offset + ctx->hidden.androidio.size + offset;
                break;
            default:
                return SDL_SetError("Unknown value for 'whence'");
        }

        ret = lseek(ctx->hidden.androidio.fd, (off_t)offset, SEEK_SET);
        if (ret == -1) return -1;
        ctx->hidden.androidio.position = ret - ctx->hidden.androidio.offset;
    } else {
        Sint64 newPosition;
        Sint64 movement;

        switch (whence) {
            case RW_SEEK_SET:
                newPosition = offset;
                break;
            case RW_SEEK_CUR:
                newPosition = ctx->hidden.androidio.position + offset;
                break;
            case RW_SEEK_END:
                newPosition = ctx->hidden.androidio.size + offset;
                break;
            default:
                return SDL_SetError("Unknown value for 'whence'");
        }

        /* Validate the new position */
        if (newPosition < 0) {
            return SDL_Error(SDL_EFSEEK);
        }
        if (newPosition > ctx->hidden.androidio.size) {
            newPosition = ctx->hidden.androidio.size;
        }

        movement = newPosition - ctx->hidden.androidio.position;
        if (movement > 0) {
            unsigned char buffer[4096];

            /* The easy case where we're seeking forwards */
            while (movement > 0) {
                Sint64 amount = sizeof (buffer);
                size_t result;
                if (amount > movement) {
                    amount = movement;
                }
                result = Android_JNI_FileRead(ctx, buffer, 1, (size_t)amount);
                if (result <= 0) {
                    /* Failed to read/skip the required amount, so fail */
                    return -1;
                }

                movement -= result;
            }

        } else if (movement < 0) {
            /* We can't seek backwards so we have to reopen the file and seek */
            /* forwards which obviously isn't very efficient */
            Internal_Android_JNI_FileClose(ctx, SDL_FALSE);
            Internal_Android_JNI_FileOpen(ctx);
            Android_JNI_FileSeek(ctx, newPosition, RW_SEEK_SET);
        }
    }

    return ctx->hidden.androidio.position;

}

int Android_JNI_FileClose(SDL_RWops *ctx)
{
    return Internal_Android_JNI_FileClose(ctx, SDL_TRUE);
}

int Android_JNI_SetClipboardText(const char *text)
{
    JNIEnv *env = Android_JNI_GetEnv();
    jstring string = (*env)->NewStringUTF(env, text);
    (*env)->CallStaticVoidMethod(env, mActivityClass, midClipboardSetText, string);
    (*env)->DeleteLocalRef(env, string);
    return 0;
}

char* Android_JNI_GetClipboardText(void)
{
    JNIEnv *env = Android_JNI_GetEnv();
    char *text = NULL;
    jstring string;

    string = (*env)->CallStaticObjectMethod(env, mActivityClass, midClipboardGetText);
    if (string) {
        const char *utf = (*env)->GetStringUTFChars(env, string, 0);
        if (utf) {
            text = SDL_strdup(utf);
            (*env)->ReleaseStringUTFChars(env, string, utf);
        }
        (*env)->DeleteLocalRef(env, string);
    }

    return (text == NULL) ? SDL_strdup("") : text;
}

SDL_bool Android_JNI_HasClipboardText(void)
{
    JNIEnv *env = Android_JNI_GetEnv();
    jboolean retval = (*env)->CallStaticBooleanMethod(env, mActivityClass, midClipboardHasText);
    return (retval == JNI_TRUE) ? SDL_TRUE : SDL_FALSE;
}

/* returns 0 on success or -1 on error (others undefined then)
 * returns truthy or falsy value in plugged, charged and battery
 * returns the value in seconds and percent or -1 if not available
 */
int Android_JNI_GetPowerInfo(int *plugged, int *charged, int *battery, int *seconds, int *percent)
{
    struct LocalReferenceHolder refs = LocalReferenceHolder_Setup(__FUNCTION__);
    JNIEnv *env = Android_JNI_GetEnv();
    jmethodID mid;
    jobject context;
    jstring action;
    jclass cls;
    jobject filter;
    jobject intent;
    jstring iname;
    jmethodID imid;
    jstring bname;
    jmethodID bmid;
    if (!LocalReferenceHolder_Init(&refs, env)) {
        LocalReferenceHolder_Cleanup(&refs);
        return -1;
    }


    /* context = SDLActivity.getContext(); */
    context = (*env)->CallStaticObjectMethod(env, mActivityClass, midGetContext);

    action = (*env)->NewStringUTF(env, "android.intent.action.BATTERY_CHANGED");

    cls = (*env)->FindClass(env, "android/content/IntentFilter");

    mid = (*env)->GetMethodID(env, cls, "<init>", "(Ljava/lang/String;)V");
    filter = (*env)->NewObject(env, cls, mid, action);

    (*env)->DeleteLocalRef(env, action);

    mid = (*env)->GetMethodID(env, mActivityClass, "registerReceiver", "(Landroid/content/BroadcastReceiver;Landroid/content/IntentFilter;)Landroid/content/Intent;");
    intent = (*env)->CallObjectMethod(env, context, mid, NULL, filter);

    (*env)->DeleteLocalRef(env, filter);

    cls = (*env)->GetObjectClass(env, intent);

    imid = (*env)->GetMethodID(env, cls, "getIntExtra", "(Ljava/lang/String;I)I");

    /* Watch out for C89 scoping rules because of the macro */
#define GET_INT_EXTRA(var, key) \
    int var; \
    iname = (*env)->NewStringUTF(env, key); \
    (var) = (*env)->CallIntMethod(env, intent, imid, iname, -1); \
    (*env)->DeleteLocalRef(env, iname);

    bmid = (*env)->GetMethodID(env, cls, "getBooleanExtra", "(Ljava/lang/String;Z)Z");

    /* Watch out for C89 scoping rules because of the macro */
#define GET_BOOL_EXTRA(var, key) \
    int var; \
    bname = (*env)->NewStringUTF(env, key); \
    (var) = (*env)->CallBooleanMethod(env, intent, bmid, bname, JNI_FALSE); \
    (*env)->DeleteLocalRef(env, bname);

    if (plugged) {
        /* Watch out for C89 scoping rules because of the macro */
        GET_INT_EXTRA(plug, "plugged") /* == BatteryManager.EXTRA_PLUGGED (API 5) */
        if (plug == -1) {
            LocalReferenceHolder_Cleanup(&refs);
            return -1;
        }
        /* 1 == BatteryManager.BATTERY_PLUGGED_AC */
        /* 2 == BatteryManager.BATTERY_PLUGGED_USB */
        *plugged = (0 < plug) ? 1 : 0;
    }

    if (charged) {
        /* Watch out for C89 scoping rules because of the macro */
        GET_INT_EXTRA(status, "status") /* == BatteryManager.EXTRA_STATUS (API 5) */
        if (status == -1) {
            LocalReferenceHolder_Cleanup(&refs);
            return -1;
        }
        /* 5 == BatteryManager.BATTERY_STATUS_FULL */
        *charged = (status == 5) ? 1 : 0;
    }

    if (battery) {
        GET_BOOL_EXTRA(present, "present") /* == BatteryManager.EXTRA_PRESENT (API 5) */
        *battery = present ? 1 : 0;
    }

    if (seconds) {
        *seconds = -1; /* not possible */
    }

    if (percent) {
        int level;
        int scale;

        /* Watch out for C89 scoping rules because of the macro */
        {
            GET_INT_EXTRA(level_temp, "level") /* == BatteryManager.EXTRA_LEVEL (API 5) */
            level = level_temp;
        }
        /* Watch out for C89 scoping rules because of the macro */
        {
            GET_INT_EXTRA(scale_temp, "scale") /* == BatteryManager.EXTRA_SCALE (API 5) */
            scale = scale_temp;
        }

        if ((level == -1) || (scale == -1)) {
            LocalReferenceHolder_Cleanup(&refs);
            return -1;
        }
        *percent = level * 100 / scale;
    }

    (*env)->DeleteLocalRef(env, intent);

    LocalReferenceHolder_Cleanup(&refs);
    return 0;
}

/* Add all touch devices */
void Android_JNI_InitTouch(void) {
     JNIEnv *env = Android_JNI_GetEnv();
    (*env)->CallStaticVoidMethod(env, mActivityClass, midInitTouch);
}

void Android_JNI_PollInputDevices(void)
{
    JNIEnv *env = Android_JNI_GetEnv();
    (*env)->CallStaticVoidMethod(env, mControllerManagerClass, midPollInputDevices);
}

void Android_JNI_PollHapticDevices(void)
{
    JNIEnv *env = Android_JNI_GetEnv();
    (*env)->CallStaticVoidMethod(env, mControllerManagerClass, midPollHapticDevices);
}

void Android_JNI_HapticRun(int device_id, float intensity, int length)
{
    JNIEnv *env = Android_JNI_GetEnv();
    (*env)->CallStaticVoidMethod(env, mControllerManagerClass, midHapticRun, device_id, intensity, length);
}

void Android_JNI_HapticStop(int device_id)
{
    JNIEnv *env = Android_JNI_GetEnv();
    (*env)->CallStaticVoidMethod(env, mControllerManagerClass, midHapticStop, device_id);
}

/* See SDLActivity.java for constants. */
#define COMMAND_SET_KEEP_SCREEN_ON    5

/* sends message to be handled on the UI event dispatch thread */
int Android_JNI_SendMessage(int command, int param)
{
    JNIEnv *env = Android_JNI_GetEnv();
    jboolean success;
    success = (*env)->CallStaticBooleanMethod(env, mActivityClass, midSendMessage, command, param);
    return success ? 0 : -1;
}

void Android_JNI_SuspendScreenSaver(SDL_bool suspend)
{
    Android_JNI_SendMessage(COMMAND_SET_KEEP_SCREEN_ON, (suspend == SDL_FALSE) ? 0 : 1);
}

void Android_JNI_ShowTextInput(SDL_Rect *inputRect)
{
    JNIEnv *env = Android_JNI_GetEnv();
    (*env)->CallStaticBooleanMethod(env, mActivityClass, midShowTextInput,
                               inputRect->x,
                               inputRect->y,
                               inputRect->w,
                               inputRect->h );
}

void Android_JNI_HideTextInput(void)
{
    /* has to match Activity constant */
    const int COMMAND_TEXTEDIT_HIDE = 3;
    Android_JNI_SendMessage(COMMAND_TEXTEDIT_HIDE, 0);
}

SDL_bool Android_JNI_IsScreenKeyboardShown(void)
{
    JNIEnv *env = Android_JNI_GetEnv();
    jboolean is_shown = 0;
    is_shown = (*env)->CallStaticBooleanMethod(env, mActivityClass, midIsScreenKeyboardShown);
    return is_shown;
}

SDL_bool Android_JNI_CanScreenKeyboardShown(void)
{
    JNIEnv *mEnv = Android_JNI_GetEnv();
    jboolean can_shown = 0;
    can_shown = (*mEnv)->CallStaticBooleanMethod(mEnv, mActivityClass, midCanScreenKeyboardShown);
    return can_shown;
}

int Android_JNI_ShowMessageBox(const SDL_MessageBoxData *messageboxdata, int *buttonid)
{
    JNIEnv *env;
    jclass clazz;
    jmethodID mid;
    jobject context;
    jstring title;
    jstring message;
    jintArray button_flags;
    jintArray button_ids;
    jobjectArray button_texts;
    jintArray colors;
    jobject text;
    jint temp;
    int i;

    env = Android_JNI_GetEnv();

    /* convert parameters */

    clazz = (*env)->FindClass(env, "java/lang/String");

    title = (*env)->NewStringUTF(env, messageboxdata->title);
    message = (*env)->NewStringUTF(env, messageboxdata->message);

    button_flags = (*env)->NewIntArray(env, messageboxdata->numbuttons);
    button_ids = (*env)->NewIntArray(env, messageboxdata->numbuttons);
    button_texts = (*env)->NewObjectArray(env, messageboxdata->numbuttons,
        clazz, NULL);
    for (i = 0; i < messageboxdata->numbuttons; ++i) {
        const SDL_MessageBoxButtonData *sdlButton;

        if (messageboxdata->flags & SDL_MESSAGEBOX_BUTTONS_RIGHT_TO_LEFT) {
            sdlButton = &messageboxdata->buttons[messageboxdata->numbuttons - 1 - i];
        } else {
            sdlButton = &messageboxdata->buttons[i];
        }

        temp = sdlButton->flags;
        (*env)->SetIntArrayRegion(env, button_flags, i, 1, &temp);
        temp = sdlButton->buttonid;
        (*env)->SetIntArrayRegion(env, button_ids, i, 1, &temp);
        text = (*env)->NewStringUTF(env, sdlButton->text);
        (*env)->SetObjectArrayElement(env, button_texts, i, text);
        (*env)->DeleteLocalRef(env, text);
    }

    if (messageboxdata->colorScheme) {
        colors = (*env)->NewIntArray(env, SDL_MESSAGEBOX_COLOR_MAX);
        for (i = 0; i < SDL_MESSAGEBOX_COLOR_MAX; ++i) {
            temp = (0xFFU << 24) |
                   (messageboxdata->colorScheme->colors[i].r << 16) |
                   (messageboxdata->colorScheme->colors[i].g << 8) |
                   (messageboxdata->colorScheme->colors[i].b << 0);
            (*env)->SetIntArrayRegion(env, colors, i, 1, &temp);
        }
    } else {
        colors = NULL;
    }

    (*env)->DeleteLocalRef(env, clazz);

    /* context = SDLActivity.getContext(); */
    context = (*env)->CallStaticObjectMethod(env, mActivityClass, midGetContext);

    clazz = (*env)->GetObjectClass(env, context);

    mid = (*env)->GetMethodID(env, clazz,
        "messageboxShowMessageBox", "(ILjava/lang/String;Ljava/lang/String;[I[I[Ljava/lang/String;[I)I");
    *buttonid = (*env)->CallIntMethod(env, context, mid,
        messageboxdata->flags,
        title,
        message,
        button_flags,
        button_ids,
        button_texts,
        colors);

    (*env)->DeleteLocalRef(env, context);
    (*env)->DeleteLocalRef(env, clazz);

    /* delete parameters */

    (*env)->DeleteLocalRef(env, title);
    (*env)->DeleteLocalRef(env, message);
    (*env)->DeleteLocalRef(env, button_flags);
    (*env)->DeleteLocalRef(env, button_ids);
    (*env)->DeleteLocalRef(env, button_texts);
    (*env)->DeleteLocalRef(env, colors);

    return 0;
}

/*
//////////////////////////////////////////////////////////////////////////////
//
// Functions exposed to SDL applications in SDL_system.h
//////////////////////////////////////////////////////////////////////////////
*/

void *SDL_AndroidGetJNIEnv(void)
{
    return Android_JNI_GetEnv();
}

void *SDL_AndroidGetActivity(void)
{
    /* See SDL_system.h for caveats on using this function. */

    JNIEnv *env = Android_JNI_GetEnv();
    if (!env) {
        return NULL;
    }

    /* return SDLActivity.getContext(); */
    return (*env)->CallStaticObjectMethod(env, mActivityClass, midGetContext);
}

int SDL_GetAndroidSDKVersion(void)
{
    static int sdk_version;
    if (!sdk_version) {
        char sdk[PROP_VALUE_MAX] = {0};
        if (__system_property_get("ro.build.version.sdk", sdk) != 0) {
            sdk_version = SDL_atoi(sdk);
        }
    }
    return sdk_version;
}

SDL_bool SDL_IsAndroidTablet(void)
{
    JNIEnv *env = Android_JNI_GetEnv();
    return (*env)->CallStaticBooleanMethod(env, mActivityClass, midIsTablet);
}

SDL_bool SDL_IsAndroidTV(void)
{
    JNIEnv *env = Android_JNI_GetEnv();
    return (*env)->CallStaticBooleanMethod(env, mActivityClass, midIsAndroidTV);
}

SDL_bool SDL_IsChromebook(void)
{
    JNIEnv *env = Android_JNI_GetEnv();
    return (*env)->CallStaticBooleanMethod(env, mActivityClass, midIsChromebook);
}

SDL_bool SDL_IsDeXMode(void)
{
    JNIEnv *env = Android_JNI_GetEnv();
    return (*env)->CallStaticBooleanMethod(env, mActivityClass, midIsDeXMode);
}

void SDL_AndroidBackButton(void)
{
    JNIEnv *env = Android_JNI_GetEnv();
    (*env)->CallStaticVoidMethod(env, mActivityClass, midManualBackButton);
}

const char * SDL_AndroidGetInternalStoragePath(void)
{
    static char *s_AndroidInternalFilesPath = NULL;

    if (!s_AndroidInternalFilesPath) {
        struct LocalReferenceHolder refs = LocalReferenceHolder_Setup(__FUNCTION__);
        jmethodID mid;
        jobject context;
        jobject fileObject;
        jstring pathString;
        const char *path;

        JNIEnv *env = Android_JNI_GetEnv();
        if (!LocalReferenceHolder_Init(&refs, env)) {
            LocalReferenceHolder_Cleanup(&refs);
            return NULL;
        }

        /* context = SDLActivity.getContext(); */
        context = (*env)->CallStaticObjectMethod(env, mActivityClass, midGetContext);
        if (!context) {
            SDL_SetError("Couldn't get Android context!");
            LocalReferenceHolder_Cleanup(&refs);
            return NULL;
        }

        /* fileObj = context.getFilesDir(); */
        mid = (*env)->GetMethodID(env, (*env)->GetObjectClass(env, context),
                "getFilesDir", "()Ljava/io/File;");
        fileObject = (*env)->CallObjectMethod(env, context, mid);
        if (!fileObject) {
            SDL_SetError("Couldn't get internal directory");
            LocalReferenceHolder_Cleanup(&refs);
            return NULL;
        }

        /* path = fileObject.getCanonicalPath(); */
        mid = (*env)->GetMethodID(env, (*env)->GetObjectClass(env, fileObject),
                "getCanonicalPath", "()Ljava/lang/String;");
        pathString = (jstring)(*env)->CallObjectMethod(env, fileObject, mid);
        if (Android_JNI_ExceptionOccurred(SDL_FALSE)) {
            LocalReferenceHolder_Cleanup(&refs);
            return NULL;
        }

        path = (*env)->GetStringUTFChars(env, pathString, NULL);
        s_AndroidInternalFilesPath = SDL_strdup(path);
        (*env)->ReleaseStringUTFChars(env, pathString, path);

        LocalReferenceHolder_Cleanup(&refs);
    }
    return s_AndroidInternalFilesPath;
}

int SDL_AndroidGetExternalStorageState(void)
{
    struct LocalReferenceHolder refs = LocalReferenceHolder_Setup(__FUNCTION__);
    jmethodID mid;
    jclass cls;
    jstring stateString;
    const char *state;
    int stateFlags;

    JNIEnv *env = Android_JNI_GetEnv();
    if (!LocalReferenceHolder_Init(&refs, env)) {
        LocalReferenceHolder_Cleanup(&refs);
        return 0;
    }

    cls = (*env)->FindClass(env, "android/os/Environment");
    mid = (*env)->GetStaticMethodID(env, cls,
            "getExternalStorageState", "()Ljava/lang/String;");
    stateString = (jstring)(*env)->CallStaticObjectMethod(env, cls, mid);

    state = (*env)->GetStringUTFChars(env, stateString, NULL);

    /* Print an info message so people debugging know the storage state */
    __android_log_print(ANDROID_LOG_INFO, "SDL", "external storage state: %s", state);

    if (SDL_strcmp(state, "mounted") == 0) {
        stateFlags = SDL_ANDROID_EXTERNAL_STORAGE_READ |
                     SDL_ANDROID_EXTERNAL_STORAGE_WRITE;
    } else if (SDL_strcmp(state, "mounted_ro") == 0) {
        stateFlags = SDL_ANDROID_EXTERNAL_STORAGE_READ;
    } else {
        stateFlags = 0;
    }
    (*env)->ReleaseStringUTFChars(env, stateString, state);

    LocalReferenceHolder_Cleanup(&refs);
    return stateFlags;
}

const char * SDL_AndroidGetExternalStoragePath(void)
{
    static char *s_AndroidExternalFilesPath = NULL;

    if (!s_AndroidExternalFilesPath) {
        struct LocalReferenceHolder refs = LocalReferenceHolder_Setup(__FUNCTION__);
        jmethodID mid;
        jobject context;
        jobject fileObject;
        jstring pathString;
        const char *path;

        JNIEnv *env = Android_JNI_GetEnv();
        if (!LocalReferenceHolder_Init(&refs, env)) {
            LocalReferenceHolder_Cleanup(&refs);
            return NULL;
        }

        /* context = SDLActivity.getContext(); */
        context = (*env)->CallStaticObjectMethod(env, mActivityClass, midGetContext);

        /* fileObj = context.getExternalFilesDir(); */
        mid = (*env)->GetMethodID(env, (*env)->GetObjectClass(env, context),
                "getExternalFilesDir", "(Ljava/lang/String;)Ljava/io/File;");
        fileObject = (*env)->CallObjectMethod(env, context, mid, NULL);
        if (!fileObject) {
            SDL_SetError("Couldn't get external directory");
            LocalReferenceHolder_Cleanup(&refs);
            return NULL;
        }

        /* path = fileObject.getAbsolutePath(); */
        mid = (*env)->GetMethodID(env, (*env)->GetObjectClass(env, fileObject),
                "getAbsolutePath", "()Ljava/lang/String;");
        pathString = (jstring)(*env)->CallObjectMethod(env, fileObject, mid);

        path = (*env)->GetStringUTFChars(env, pathString, NULL);
        s_AndroidExternalFilesPath = SDL_strdup(path);
        (*env)->ReleaseStringUTFChars(env, pathString, path);

        LocalReferenceHolder_Cleanup(&refs);
    }
    return s_AndroidExternalFilesPath;
}

void Android_JNI_GetManifestEnvironmentVariables(void)
{
    if (!mActivityClass || !midGetManifestEnvironmentVariables) {
        __android_log_print(ANDROID_LOG_WARN, "SDL", "Request to get environment variables before JNI is ready");
        return;
    }

    if (!bHasEnvironmentVariables) {
        JNIEnv *env = Android_JNI_GetEnv();
        SDL_bool ret = (*env)->CallStaticBooleanMethod(env, mActivityClass, midGetManifestEnvironmentVariables);
        if (ret) {
            bHasEnvironmentVariables = SDL_TRUE;
        }
    }
}

int Android_JNI_CreateCustomCursor(SDL_Surface *surface, int hot_x, int hot_y)
{
    JNIEnv *env = Android_JNI_GetEnv();
    int custom_cursor = 0;
    jintArray pixels;
    pixels = (*env)->NewIntArray(env, surface->w * surface->h);
    if (pixels) {
        (*env)->SetIntArrayRegion(env, pixels, 0, surface->w * surface->h, (int *)surface->pixels);
        custom_cursor = (*env)->CallStaticIntMethod(env, mActivityClass, midCreateCustomCursor, pixels, surface->w, surface->h, hot_x, hot_y);
        (*env)->DeleteLocalRef(env, pixels);
    } else {
        SDL_OutOfMemory();
    }
    return custom_cursor;
}


SDL_bool Android_JNI_SetCustomCursor(int cursorID)
{
    JNIEnv *env = Android_JNI_GetEnv();
    return (*env)->CallStaticBooleanMethod(env, mActivityClass, midSetCustomCursor, cursorID);
}

SDL_bool Android_JNI_SetSystemCursor(int cursorID)
{
    JNIEnv *env = Android_JNI_GetEnv();
    return (*env)->CallStaticBooleanMethod(env, mActivityClass, midSetSystemCursor, cursorID);
}

SDL_bool Android_JNI_SupportsRelativeMouse(void)
{
    JNIEnv *env = Android_JNI_GetEnv();
    return (*env)->CallStaticBooleanMethod(env, mActivityClass, midSupportsRelativeMouse);
}

SDL_bool Android_JNI_SetRelativeMouseEnabled(SDL_bool enabled)
{
    JNIEnv *env = Android_JNI_GetEnv();
    return (*env)->CallStaticBooleanMethod(env, mActivityClass, midSetRelativeMouseEnabled, (enabled == 1));
}

SDL_bool Android_JNI_RequestPermission(const char *permission)
{
    JNIEnv *env = Android_JNI_GetEnv();
	const int requestCode = 1;

	/* Wait for any pending request on another thread */
	while (SDL_AtomicGet(&bPermissionRequestPending) == SDL_TRUE) {
		SDL_Delay(10);
	}
	SDL_AtomicSet(&bPermissionRequestPending, SDL_TRUE);

    jstring jpermission = (*env)->NewStringUTF(env, permission);
    (*env)->CallStaticVoidMethod(env, mActivityClass, midRequestPermission, jpermission, requestCode);
    (*env)->DeleteLocalRef(env, jpermission);

	/* Wait for the request to complete */
	while (SDL_AtomicGet(&bPermissionRequestPending) == SDL_TRUE) {
		SDL_Delay(10);
	}
	return bPermissionRequestResult;
}

jclass Android_JNI_GetActivityClass(void)
{
    return mActivityClass;
}

JavaVM* Android_JNI_GetJavaVM(void)
{
	return mJavaVM;
}

jobject Android_JNI_GetActivityObject(void)
{
	jmethodID mid;
	jobject context;
	JNIEnv* mEnv;

	mEnv = Android_JNI_GetEnv();

	// context = SDLActivity.getContext(); 
	mid = (*mEnv)->GetStaticMethodID(mEnv, mActivityClass,
		"getContext", "()Landroid/content/Context;");
	context = (*mEnv)->CallStaticObjectMethod(mEnv, mActivityClass, mid);

	return context;
}

typedef enum
{
	asset_type_none = 0,
    asset_type_directory,
    asset_type_file,
} asset_type;

static int Android_JNI_AssetType(const char* dir, jboolean directory)
{
	// notice: AssetManager.list is very consumption of cpu!
	// for example, PE-TL10(Android4.4.2) requires 60 msecond almostly.
	struct LocalReferenceHolder refs = LocalReferenceHolder_Setup(__FUNCTION__);
	jmethodID mid;
	jobject context;
	jstring jstr;
	JNIEnv* mEnv;
	int type;

	if (!SDL_strchr(dir, '/')) {
		return asset_type_none;
	}

	mEnv = Android_JNI_GetEnv();
	if (!LocalReferenceHolder_Init(&refs, mEnv)) {
		LocalReferenceHolder_Cleanup(&refs);
		return asset_type_none;
	}

    // context = SDLActivity.getContext(); 
    mid = (*mEnv)->GetStaticMethodID(mEnv, mActivityClass,
            "getContext","()Landroid/content/Context;");
    context = (*mEnv)->CallStaticObjectMethod(mEnv, mActivityClass, mid);

	jstr = (jstring)((*mEnv)->NewStringUTF(mEnv, dir));
    type = (*mEnv)->CallStaticIntMethod(mEnv, mActivityClass, midGetAssetType, context, jstr, directory);


	(*mEnv)->DeleteLocalRef(mEnv, jstr);
    LocalReferenceHolder_Cleanup(&refs);

	return type;
}

#include <android/asset_manager_jni.h>
/*
static int Android_JNI_AssetType2(const char* dir, jboolean directory)
{
	if (!SDL_strchr(dir, '/')) {
		return asset_type_none;
	}

	struct LocalReferenceHolder refs = LocalReferenceHolder_Setup(__FUNCTION__);
	JNIEnv* mEnv = Android_JNI_GetEnv();
	if (!LocalReferenceHolder_Init(&refs, mEnv)) {
		LocalReferenceHolder_Cleanup(&refs);
		return asset_type_none;
	}

	// context = SDLActivity.getContext(); 
    jmethodID mid = (*mEnv)->GetStaticMethodID(mEnv, mActivityClass,
            "getContext","()Landroid/content/Context;");
    jobject context = (*mEnv)->CallStaticObjectMethod(mEnv, mActivityClass, mid);

    // assetManager = context.getAssets(); 
    mid = (*mEnv)->GetMethodID(mEnv, (*mEnv)->GetObjectClass(mEnv, context),
            "getAssets", "()Landroid/content/res/AssetManager;");
    jobject assetManager = (*mEnv)->CallObjectMethod(mEnv, context, mid);
	AAssetManager* mgr = AAssetManager_fromJava(mEnv, assetManager);

	int type = asset_type_none;
	if (directory) {
		// AAssetManager_openDir is too slow! 66ms, 74ms etc.
		AAssetDir* h = AAssetManager_openDir(mgr, dir);
		if (h) {
			AAssetDir_close(h);
			type =  asset_type_directory;
		}
	} else {
		AAsset* h = AAssetManager_open(mgr, dir, AASSET_MODE_UNKNOWN);
		if (h) {
			AAsset_close(h);
			type = asset_type_file;
		}

	}

	LocalReferenceHolder_Cleanup(&refs);
	return type;
}
*/
SDL_bool Android_JNI_IsDirectory(const char* dir)
{
	int type = Android_JNI_AssetType(dir, JNI_TRUE);
	return type == asset_type_directory? SDL_TRUE: SDL_FALSE;
}

SDL_bool Android_JNI_IsFile(const char* file)
{
	int type = Android_JNI_AssetType(file, JNI_FALSE);
	return type == asset_type_file? SDL_TRUE: SDL_FALSE;
}

int64_t Android_JNI_getLength64(char const* file)
{
	// Must be a valid name
	if (!file || !file[0] || file[0] == '/') {
		return 0;
	}

	struct LocalReferenceHolder refs = LocalReferenceHolder_Setup(__FUNCTION__);
	JNIEnv* mEnv = Android_JNI_GetEnv();
	if (!LocalReferenceHolder_Init(&refs, mEnv)) {
		LocalReferenceHolder_Cleanup(&refs);
		return 0;
	}

	// context = SDLActivity.getContext(); 
    jmethodID mid = (*mEnv)->GetStaticMethodID(mEnv, mActivityClass,
            "getContext","()Landroid/content/Context;");
    jobject context = (*mEnv)->CallStaticObjectMethod(mEnv, mActivityClass, mid);

    // assetManager = context.getAssets(); 
    mid = (*mEnv)->GetMethodID(mEnv, (*mEnv)->GetObjectClass(mEnv, context),
            "getAssets", "()Landroid/content/res/AssetManager;");
    jobject assetManager = (*mEnv)->CallObjectMethod(mEnv, context, mid);
	AAssetManager* mgr = AAssetManager_fromJava(mEnv, assetManager);

	AAsset* asset = AAssetManager_open(mgr, file, AASSET_MODE_STREAMING);
	if (!asset) {
		LocalReferenceHolder_Cleanup(&refs);
		return 0;
	}
	off64_t length = AAsset_getLength64(asset);
	AAsset_close(asset);
	
	LocalReferenceHolder_Cleanup(&refs);

	return length;
}

typedef struct {
	char* data;
	int length;
	int pos;
} SDL_AndroidDIR;

SDL_DIR* Android_JNI_OpenDir(char const* dir)
{
	// use AAssetManager_openDir, AAssetDir_getNextFileName, AAssetDir_close can not enumrate subdirectory.
	// so use AssetManager.list(...)
	SDL_DIR* result = NULL;
	SDL_AndroidDIR* data = NULL;

	// Must be a valid name
	if (!dir || !dir[0] || dir[0] == '/') {
		return NULL;
	}

	struct LocalReferenceHolder refs = LocalReferenceHolder_Setup(__FUNCTION__);
	jmethodID mid;
	jobject context;
	jstring jstr;
	JNIEnv* mEnv;

	mEnv = Android_JNI_GetEnv();
	if (!LocalReferenceHolder_Init(&refs, mEnv)) {
		LocalReferenceHolder_Cleanup(&refs);
		return NULL;
	}

    // context = SDLActivity.getContext(); 
    mid = (*mEnv)->GetStaticMethodID(mEnv, mActivityClass,
            "getContext","()Landroid/content/Context;");
    context = (*mEnv)->CallStaticObjectMethod(mEnv, mActivityClass, mid);

	jstr = (jstring)((*mEnv)->NewStringUTF(mEnv, dir));
    jobject files = (*mEnv)->CallStaticObjectMethod(mEnv, mActivityClass, midOpenDir, context, jstr);
	(*mEnv)->DeleteLocalRef(mEnv, jstr);

	mid = (*mEnv)->GetMethodID(mEnv, (*mEnv)->GetObjectClass(mEnv, files), "size", "()I");
	int count = (*mEnv)->CallIntMethod(mEnv, files, mid);

	result = (SDL_DIR*)SDL_malloc(sizeof(SDL_DIR));
	if (!result) {
		return NULL;
	}
	data = (SDL_AndroidDIR*)SDL_malloc(sizeof(*data));
    if (!data) {
		SDL_free(result);
		return NULL;
    }
	SDL_memset(data, 0, sizeof(*data));

	int pos = 0;
	for (int at = 0; at < count; at ++) {
		// BluetoothGattService service = services.get(at);
		// uuid = service.getUuid().toString();
		mid = (*mEnv)->GetMethodID(mEnv, (*mEnv)->GetObjectClass(mEnv, files), "get", "(I)Ljava/lang/Object;");
		jstring name_jstr = (*mEnv)->CallObjectMethod(mEnv, files, mid, at);

		const char* name_cstr = (*mEnv)->GetStringUTFChars(mEnv, name_jstr, 0);

		if (at == 0) {
			int length = SDL_atoi(name_cstr);
			data->data = (char*)SDL_malloc(length);
			if (!data->data) {
				SDL_free(data);
				SDL_free(result);
				return NULL;
			}
			SDL_memset(data->data, 0, length);
			data->length = length;

		} else {
			int len = (int)SDL_strlen(name_cstr);
			SDL_memcpy(data->data + pos, name_cstr, len);
			pos += len + 1;
		}

		(*mEnv)->ReleaseStringUTFChars(mEnv, name_jstr, name_cstr);
		(*mEnv)->DeleteLocalRef(mEnv, name_jstr);
	}

    LocalReferenceHolder_Cleanup(&refs);

	SDL_strlcpy(result->directory, dir, sizeof(result->directory));
	result->driverdata = data;

	return result;
}

SDL_dirent2* Android_JNI_ReadDir(SDL_DIR* dir)
{
	if (!dir) {
		return NULL;
	}
	SDL_AndroidDIR* data = (SDL_AndroidDIR*)dir->driverdata;

	if (data->pos == data->length) {
		return NULL;

	} else {
		char* filename = data->data + data->pos;

		SDL_strlcpy(dir->dirent.name, filename, sizeof(dir->dirent.name));
		data->pos += SDL_strlen(filename) + 1;

		int dir_size = (int)SDL_strlen(dir->directory);
		int size = dir_size + 1 + (int)SDL_strlen(filename) + 1;
		char* tmp = SDL_malloc(size);
		SDL_memcpy(tmp, dir->directory, dir_size);
		tmp[dir_size] = '/';
		SDL_memcpy(tmp + dir_size + 1, filename, SDL_strlen(filename));
		tmp[size - 1] = '\0';

		if (Android_JNI_IsDirectory(tmp)) {
			dir->dirent.mode = SDL_S_IFDIR;
			dir->dirent.size = 0;
		} else {
			dir->dirent.mode = SDL_S_IFREG;
			dir->dirent.size = Android_JNI_getLength64(tmp);
		}

		dir->dirent.ctime = 0;
		dir->dirent.mtime = 0;
		dir->dirent.atime = 0;

		SDL_free(tmp);

		return &dir->dirent;
	}
}

int Android_JNI_CloseDir(SDL_DIR* dir)
{
	int ret = -1;
	if (dir) {
		SDL_AndroidDIR* data = (SDL_AndroidDIR*)dir->driverdata;
		// Close the search handle, if not already done.
		if (data->data) {
			SDL_free(data->data);
		}
		SDL_free(dir->driverdata);
		SDL_free(dir);

		ret = 0;
	}

	return ret;
}

SDL_bool Android_JNI_GetStat(const char* name, SDL_dirent* stat)
{
	return SDL_FALSE;
}

typedef struct
{
	char* data;
	int* pos;
} SDL_AndroidPhoto;

SDL_Photo* Android_JNI_OpenPhoto(char const* dir)
{
	// use AAssetManager_openDir, AAssetDir_getNextFileName, AAssetDir_close can not enumrate subdirectory.
	// so use AssetManager.list(...)
	SDL_Photo* result = NULL;
	SDL_AndroidPhoto* driverdata = NULL;

	struct LocalReferenceHolder refs = LocalReferenceHolder_Setup(__FUNCTION__);
	jmethodID mid;
	jobject context;
	JNIEnv* mEnv;

	mEnv = Android_JNI_GetEnv();
	if (!LocalReferenceHolder_Init(&refs, mEnv)) {
		LocalReferenceHolder_Cleanup(&refs);
		return NULL;
	}

    // context = SDLActivity.getContext(); 
    mid = (*mEnv)->GetStaticMethodID(mEnv, mActivityClass,
            "getContext","()Landroid/content/Context;");
    context = (*mEnv)->CallStaticObjectMethod(mEnv, mActivityClass, mid);

    jobject files_str = (*mEnv)->CallStaticObjectMethod(mEnv, mActivityClass, midOpenPhoto, context);
    const char* filesUTF8 = (*mEnv)->GetStringUTFChars(mEnv, files_str, 0);

	result = (SDL_Photo*)SDL_malloc(sizeof(SDL_Photo));
	SDL_memset(result, 0, sizeof(SDL_Photo));
	SDL_strlcpy(result->directory, dir, sizeof(result->directory));
	result->read_get_surface = SDL_FALSE;

	driverdata = (SDL_AndroidPhoto*)SDL_malloc(sizeof(SDL_AndroidPhoto));
	SDL_memset(driverdata, 0, sizeof(SDL_AndroidPhoto));
    if (!driverdata) {
		SDL_free(result);
		return NULL;
    }
	result->driverdata = driverdata;

	const int len = (int)SDL_strlen(filesUTF8);

	driverdata->data = (char*)SDL_malloc(len);
	SDL_memcpy(driverdata->data, filesUTF8, len);

    (*mEnv)->ReleaseStringUTFChars(mEnv, files_str, filesUTF8);

	int start = 0;
	int at = 0;
	for (; at < len; at ++) {
		const char ch = driverdata->data[at];
		if (ch == '|') {
			driverdata->data[at] = '\0';
			result->count = SDL_atoi(driverdata->data);
			driverdata->pos = (int*)SDL_malloc(result->count * sizeof(int));
			break;
		}
	}

	start = at + 1;
	int count = 0;

	for (at = start; at < len; at ++) {
		const char ch = driverdata->data[at];
		if (ch == '|') {
			driverdata->data[at] = '\0';
			driverdata->pos[count ++] = start;
			start = at + 1;
		}
	}
	// assert(count == result->count && start == len);

    LocalReferenceHolder_Cleanup(&refs);

	return result;
}

void* Android_JNI_ReadPhoto(SDL_Photo* photos, const int index, const int width, const int height)
{
	SDL_AndroidPhoto* driverdata = (SDL_AndroidPhoto*)photos->driverdata;
	return driverdata->data + driverdata->pos[index];
}

int Android_JNI_ClosePhoto(SDL_Photo* photos)
{
	int ret = -1;
	if (photos) {
		SDL_AndroidPhoto* driverdata = (SDL_AndroidPhoto*)photos->driverdata;
		if (driverdata && driverdata->data) {
			SDL_free(driverdata->data);
		}
		if (driverdata && driverdata->pos) {
			SDL_free(driverdata->pos);
		}
		SDL_free(driverdata);
		SDL_free(photos);

		ret = 0;
	}
	return ret;
}

#ifndef posix_mku32
	#define posix_mku32(l, h)		((uint32_t)(((uint16_t)(l)) | ((uint32_t)((uint16_t)(h))) << 16))
#endif

#ifndef posix_mku16
	#define posix_mku16(l, h)		((uint16_t)(((uint8_t)(l)) | ((uint16_t)((uint8_t)(h))) << 8))
#endif

SDL_bool Android_JNI_ReadCard(SDL_IDCardInfo* info)
{
	struct LocalReferenceHolder refs = LocalReferenceHolder_Setup(__FUNCTION__);
	jmethodID mid;
	jobject context;
	JNIEnv* mEnv;
	AndroidBitmapInfo bmpinfo;
	void* bmppixels;

	mEnv = Android_JNI_GetEnv();
	if (!LocalReferenceHolder_Init(&refs, mEnv)) {
		LocalReferenceHolder_Cleanup(&refs);
		return SDL_FALSE;
	}

    // context = SDLActivity.getContext(); 
    mid = (*mEnv)->GetStaticMethodID(mEnv, mActivityClass,
            "getContext","()Landroid/content/Context;");
    context = (*mEnv)->CallStaticObjectMethod(mEnv, mActivityClass, mid);

	jobject jListObj = (*mEnv)->CallStaticObjectMethod(mEnv, mActivityClass, midReadCard, context);
	if (!jListObj) {
		SDL_Log("Android_JNI_ReadCard, jListObj is nullptr");
		return SDL_FALSE;
	}
	mid = (*mEnv)->GetMethodID(mEnv, (*mEnv)->GetObjectClass(mEnv, jListObj), "size", "()I");
	int count = (*mEnv)->CallIntMethod(mEnv, jListObj, mid);

	mid = (*mEnv)->GetMethodID(mEnv, (*mEnv)->GetObjectClass(mEnv, jListObj), "get", "(I)Ljava/lang/Object;");
	SDL_bool ret = SDL_FALSE;
	for (int at = 0; at < count; at ++) {
		ret = SDL_FALSE;
		jobject jInfoObj = (*mEnv)->CallObjectMethod(mEnv, jListObj, mid, at);
		if (!jInfoObj) {
			SDL_Log("Android_JNI_ReadCard, jInfoObj is nullptr");
			return SDL_FALSE;
		}
		jclass jInfoClass = (*mEnv)->GetObjectClass(mEnv, jInfoObj);

		// cardtype
		jfieldID fid = (*mEnv)->GetFieldID(mEnv, jInfoClass, "cardType", "I");
		info->type = (*mEnv)->GetIntField(mEnv, jInfoObj, fid);

		// name
		fid = (*mEnv)->GetFieldID(mEnv, jInfoClass, "name", "Ljava/lang/String;");
		jobject jstr = (*mEnv)->GetObjectField(mEnv, jInfoObj, fid);
		if (!jstr) {
			SDL_Log("Android_JNI_ReadCard, name, jstr is nullptr");
			continue;
		}
		const char* utf8str = (*mEnv)->GetStringUTFChars(mEnv, jstr, 0);
		SDL_strlcpy(info->name, utf8str, sizeof(info->name));
		(*mEnv)->ReleaseStringUTFChars(mEnv, jstr, utf8str);

		// number
		fid = (*mEnv)->GetFieldID(mEnv, jInfoClass, "id", "Ljava/lang/String;");
		jstr = (*mEnv)->GetObjectField(mEnv, jInfoObj, fid);
		if (!jstr) {
			SDL_Log("Android_JNI_ReadCard, id, jstr is nullptr");
			continue;
		}
		utf8str = (*mEnv)->GetStringUTFChars(mEnv, jstr, 0);
		SDL_strlcpy(info->number, utf8str, sizeof(info->number));
		(*mEnv)->ReleaseStringUTFChars(mEnv, jstr, utf8str);

		if (info->type == SDL_CardIDCard) {
			// gender
			fid = (*mEnv)->GetFieldID(mEnv, jInfoClass, "i32gender", "I");
			info->gender = (*mEnv)->GetIntField(mEnv, jInfoObj, fid);

			// folk
			fid = (*mEnv)->GetFieldID(mEnv, jInfoClass, "i32folk", "I");
			info->folk = (*mEnv)->GetIntField(mEnv, jInfoObj, fid);

			// birthday
			fid = (*mEnv)->GetFieldID(mEnv, jInfoClass, "birthday", "Ljava/lang/String;");
			jstr = (*mEnv)->GetObjectField(mEnv, jInfoObj, fid);
			if (!jstr) {
				SDL_Log("Android_JNI_ReadCard, birthday, jstr is nullptr");
				continue;
			}
			utf8str = (*mEnv)->GetStringUTFChars(mEnv, jstr, 0);
			SDL_strlcpy(info->birthday, utf8str, sizeof(info->birthday));
			(*mEnv)->ReleaseStringUTFChars(mEnv, jstr, utf8str);

			// address
			fid = (*mEnv)->GetFieldID(mEnv, jInfoClass, "address", "Ljava/lang/String;");
			jstr = (*mEnv)->GetObjectField(mEnv, jInfoObj, fid);
			if (!jstr) {
				SDL_Log("Android_JNI_ReadCard, address, jstr is nullptr");
				continue;
			}
			utf8str = (*mEnv)->GetStringUTFChars(mEnv, jstr, 0);
			SDL_strlcpy(info->address, utf8str, sizeof(info->address));
			(*mEnv)->ReleaseStringUTFChars(mEnv, jstr, utf8str);

			// photo
			fid = (*mEnv)->GetFieldID(mEnv, jInfoClass, "photo", "Landroid/graphics/Bitmap;");
			jobject jphoto = (*mEnv)->GetObjectField(mEnv, jInfoObj, fid);
			if (!jphoto) {
				SDL_Log("Android_JNI_ReadCard, jphoto is nullptr");
				continue;
			}
			if (AndroidBitmap_getInfo(mEnv, jphoto, &bmpinfo) < 0) {
				SDL_Log("Android_JNI_ReadCard, #%i, AndroidBitmap_getInfo fail", at);
				continue;
			}
			SDL_Log("Android_JNI_ReadCard, #%i, size(%ix%i), stride(%i), format(%08x)", at, bmpinfo.width, bmpinfo.height, bmpinfo.stride, bmpinfo.format);
			if (bmpinfo.format != ANDROID_BITMAP_FORMAT_RGBA_8888) {
				continue;
			}
			if (AndroidBitmap_lockPixels(mEnv, jphoto, &bmppixels) < 0) {
				SDL_Log("Android_JNI_ReadCard, #%i, AndroidBitmap_lockPixels fail", at);
				continue;
			}

			info->photo = SDL_CreateRGBSurface(0, bmpinfo.width, bmpinfo.height, 4 * 8,
				0xFF0000, 0xFF00, 0xFF, 0xFF000000); // SDL_PIXELFORMAT_ARGB8888
			SDL_memcpy(info->photo->pixels, bmppixels, bmpinfo.stride * bmpinfo.height);

			Uint8* src = info->photo->pixels;
			int c;
			int width = bmpinfo.width;
			int height = bmpinfo.height;
			while (height--) {
				for (c = width; c; --c) {
					Uint8 tmp = src[0];
					Uint8* ptr = src + 2;
					*src = src[2];
					*ptr = tmp;
					src += 4;
				}
			}

			AndroidBitmap_unlockPixels(mEnv, jphoto);
		} else if (info->type == SDL_CardIC34) {

		} else {
			SDL_Log("Android_JNI_ReadCard, #%i, unknown cardType: %i", at, info->type);
			continue;
		}

		ret = SDL_TRUE;
	} 
    LocalReferenceHolder_Cleanup(&refs);

	return ret;
}

void Android_JNI_SetProperty(const char* key, const char* value)
{
	if (!key || key[0] == '\0' || !value || value[0] == '\0') {
		return;
	}
	SDL_Log("Android_JNI_SetProperty, key: %s, value: %s", key, value);

	struct LocalReferenceHolder refs = LocalReferenceHolder_Setup(__FUNCTION__);
	JNIEnv* mEnv;

	mEnv = Android_JNI_GetEnv();
	if (!LocalReferenceHolder_Init(&refs, mEnv)) {
		LocalReferenceHolder_Cleanup(&refs);
		return;
	}

	jstring jstrKey = (jstring)((*mEnv)->NewStringUTF(mEnv, key));
	jstring jstrValue = (jstring)((*mEnv)->NewStringUTF(mEnv, value));
    (*mEnv)->CallStaticVoidMethod(mEnv, mActivityClass, midSetProperty, jstrKey, jstrValue);
	(*mEnv)->DeleteLocalRef(mEnv, jstrKey);
	(*mEnv)->DeleteLocalRef(mEnv, jstrValue);
	
    LocalReferenceHolder_Cleanup(&refs);
}

void Android_JNI_Reboot(Uint32 ms)
{
	struct LocalReferenceHolder refs = LocalReferenceHolder_Setup(__FUNCTION__);
	JNIEnv* mEnv;

	mEnv = Android_JNI_GetEnv();
	if (!LocalReferenceHolder_Init(&refs, mEnv)) {
		LocalReferenceHolder_Cleanup(&refs);
		return;
	}

    (*mEnv)->CallStaticVoidMethod(mEnv, mActivityClass, midReboot, ms);
    LocalReferenceHolder_Cleanup(&refs);
}

void Android_JNI_Shutdown(Uint32 ms)
{
	struct LocalReferenceHolder refs = LocalReferenceHolder_Setup(__FUNCTION__);
	JNIEnv* mEnv;

	mEnv = Android_JNI_GetEnv();
	if (!LocalReferenceHolder_Init(&refs, mEnv)) {
		LocalReferenceHolder_Cleanup(&refs);
		return;
	}

    (*mEnv)->CallStaticVoidMethod(mEnv, mActivityClass, midShutdown, ms);
    LocalReferenceHolder_Cleanup(&refs);
}

void Android_JNI_SetAppType(int type)
{
	struct LocalReferenceHolder refs = LocalReferenceHolder_Setup(__FUNCTION__);
	JNIEnv* mEnv;

	mEnv = Android_JNI_GetEnv();
	if (!LocalReferenceHolder_Init(&refs, mEnv)) {
		LocalReferenceHolder_Cleanup(&refs);
		return;
	}

    (*mEnv)->CallStaticVoidMethod(mEnv, mActivityClass, midSetAppType, type);	
    LocalReferenceHolder_Cleanup(&refs);
}

SDL_bool Android_JNI_SetTime(int64_t utctime)
{
	struct LocalReferenceHolder refs = LocalReferenceHolder_Setup(__FUNCTION__);
	jobject context;
	jmethodID mid;
	JNIEnv* mEnv;

    SDL_Log("Android_JNI_SetTime---utctime: %" PRId64, utctime);

	mEnv = Android_JNI_GetEnv();
	if (!LocalReferenceHolder_Init(&refs, mEnv)) {
		LocalReferenceHolder_Cleanup(&refs);
		return SDL_FALSE;
	}

	mid = (*mEnv)->GetStaticMethodID(mEnv, mActivityClass,
            "getContext", "()Landroid/content/Context;");
	context = (*mEnv)->CallStaticObjectMethod(mEnv, mActivityClass, mid);
    jboolean ret = (*mEnv)->CallStaticBooleanMethod(mEnv, mActivityClass, midSetTime, context, utctime);
	
    LocalReferenceHolder_Cleanup(&refs);

    SDL_Log("---Android_JNI_SetTime X, utctime: %" PRId64, utctime);
	return ret;
}

void Android_JNI_UpdateApp(const char* package)
{
	if (!package || package[0] == '\0') {
		return;
	}
	SDL_Log("Android_JNI_UpdateApp, package: %s", package);

	struct LocalReferenceHolder refs = LocalReferenceHolder_Setup(__FUNCTION__);
	JNIEnv* mEnv;

	mEnv = Android_JNI_GetEnv();
	if (!LocalReferenceHolder_Init(&refs, mEnv)) {
		LocalReferenceHolder_Cleanup(&refs);
		return;
	}

	jstring jstrPackage = (jstring)((*mEnv)->NewStringUTF(mEnv, package));
    (*mEnv)->CallStaticVoidMethod(mEnv, mActivityClass, midUpdateApp, jstrPackage);
	(*mEnv)->DeleteLocalRef(mEnv, jstrPackage);
	
    LocalReferenceHolder_Cleanup(&refs);
}

void Android_JNI_NotifyMediaFileAdded(const char* filename)
{
	if (!filename || filename[0] == '\0') {
		return;
	}
	// SDL_Log("Android_JNI_NotifyMediaFileAdded, filename: %s", filename);

	struct LocalReferenceHolder refs = LocalReferenceHolder_Setup(__FUNCTION__);
	JNIEnv* mEnv;

	mEnv = Android_JNI_GetEnv();
	if (!LocalReferenceHolder_Init(&refs, mEnv)) {
		LocalReferenceHolder_Cleanup(&refs);
		return;
	}

	jstring jstrFilename = (jstring)((*mEnv)->NewStringUTF(mEnv, filename));
    (*mEnv)->CallStaticVoidMethod(mEnv, mActivityClass, midNotifyMediaFileAdded, jstrFilename);
	(*mEnv)->DeleteLocalRef(mEnv, jstrFilename);
	
    LocalReferenceHolder_Cleanup(&refs);
}

void Android_JNI_OpenUrl(const char* url)
{
	if (!url || url[0] == '\0') {
		return;
	}

	struct LocalReferenceHolder refs = LocalReferenceHolder_Setup(__FUNCTION__);
	JNIEnv* mEnv;

	mEnv = Android_JNI_GetEnv();
	if (!LocalReferenceHolder_Init(&refs, mEnv)) {
		LocalReferenceHolder_Cleanup(&refs);
		return;
	}

	jstring jstrUrl = (jstring)((*mEnv)->NewStringUTF(mEnv, url));
    (*mEnv)->CallStaticVoidMethod(mEnv, mActivityClass, midOpenUrl, jstrUrl);
	(*mEnv)->DeleteLocalRef(mEnv, jstrUrl);
	
    LocalReferenceHolder_Cleanup(&refs);
}

int Android_GetPublicDirectory(SDL_PublicDir type, char* name, int maxlen)
{
    name[0] = '\0';
	struct LocalReferenceHolder refs = LocalReferenceHolder_Setup(__FUNCTION__);
	JNIEnv* mEnv;

	mEnv = Android_JNI_GetEnv();
	if (!LocalReferenceHolder_Init(&refs, mEnv)) {
		LocalReferenceHolder_Cleanup(&refs);
		return 0;
	}

    jstring jstr = (jstring)(*mEnv)->CallStaticObjectMethod(mEnv, mActivityClass, midGetPublicDir, (jint)type);
	if (jstr == NULL) {
        SDL_Log("getPublicDir returned null");
        LocalReferenceHolder_Cleanup(&refs);
        return 0;
    }
	
    const char* utf8str = (*mEnv)->GetStringUTFChars(mEnv, jstr, NULL);
    int len = (int)SDL_strlen(utf8str);
    SDL_Log("SDL_GetPublicDirectory, utf8str: %s, len: %i", utf8str, len);

    SDL_strlcpy(name, utf8str, maxlen);
    (*mEnv)->ReleaseStringUTFChars(mEnv, jstr, utf8str);
    (*mEnv)->DeleteLocalRef(mEnv, jstr);

    LocalReferenceHolder_Cleanup(&refs);

    return len;
}

// Start screen recording (called from the C++ layer)
// @param filename Custom filename (without path or extension), e.g., "my_video"
//                 If NULL or an empty string is passed, the Java layer will automatically generate a filename.
void Android_StartScreenRecording(const char* filename)
{
	if (!filename || filename[0] == '\0') {
		return;
	}

	struct LocalReferenceHolder refs = LocalReferenceHolder_Setup(__FUNCTION__);
	JNIEnv* mEnv;

	mEnv = Android_JNI_GetEnv();
	if (!LocalReferenceHolder_Init(&refs, mEnv)) {
		LocalReferenceHolder_Cleanup(&refs);
		return;
	}

    jstring jfilename = NULL;
    jfilename = (*mEnv)->NewStringUTF(mEnv, filename);
    jboolean result = (*mEnv)->CallStaticBooleanMethod(mEnv, mActivityClass, midStartScreenRecording, jfilename);
    (*mEnv)->DeleteLocalRef(mEnv, jfilename);

    if (result == JNI_TRUE) {
        SDL_Log("Recording started, filename: %s", filename ? filename : "auto");
    } else {
        SDL_Log("Recording start failed");
    }
	
    LocalReferenceHolder_Cleanup(&refs);
}

// Stop screen recording (called from the C++ layer).
// The file path will be returned via the nativeOnRecordingStopped callback.
void Android_StopScreenRecording(char* filename, int maxlen)
{
    struct LocalReferenceHolder refs = LocalReferenceHolder_Setup(__FUNCTION__);
	JNIEnv* mEnv;

	mEnv = Android_JNI_GetEnv();
	if (!LocalReferenceHolder_Init(&refs, mEnv)) {
		LocalReferenceHolder_Cleanup(&refs);
		return;
	}
    
    jstring result = (jstring)(*mEnv)->CallStaticObjectMethod(mEnv, mActivityClass, midStopScreenRecording);
    if (result) {
        const char *path = (*mEnv)->GetStringUTFChars(mEnv, result, NULL);
        SDL_Log("Recording stopped: %s", path);
        SDL_strlcpy(filename, path, maxlen);

        (*mEnv)->ReleaseStringUTFChars(mEnv, result, path);
        (*mEnv)->DeleteLocalRef(mEnv, result);
    }

    LocalReferenceHolder_Cleanup(&refs);
}

// Check if screen recording is currently active.
SDL_bool Android_IsScreenRecording(void)
{
    struct LocalReferenceHolder refs = LocalReferenceHolder_Setup(__FUNCTION__);
	JNIEnv* mEnv;

	mEnv = Android_JNI_GetEnv();
	if (!LocalReferenceHolder_Init(&refs, mEnv)) {
		LocalReferenceHolder_Cleanup(&refs);
		return SDL_FALSE;
	}
    
    jboolean result = (*mEnv)->CallStaticBooleanMethod(mEnv, mActivityClass, midIsScreenRecording);
    
    LocalReferenceHolder_Cleanup(&refs);

    return result == JNI_TRUE? SDL_TRUE: SDL_FALSE;
}

void Android_PayWithAlipay(const char* orderinfo)
{
	if (!orderinfo || orderinfo[0] == '\0') {
		return;
	}

	struct LocalReferenceHolder refs = LocalReferenceHolder_Setup(__FUNCTION__);
	JNIEnv* mEnv;

	mEnv = Android_JNI_GetEnv();
	if (!LocalReferenceHolder_Init(&refs, mEnv)) {
		LocalReferenceHolder_Cleanup(&refs);
		return;
	}

    jstring jorderinfo = NULL;
    jorderinfo = (*mEnv)->NewStringUTF(mEnv, orderinfo);
    (*mEnv)->CallStaticVoidMethod(mEnv, mActivityClass, midPayWithAlipay, jorderinfo);
    (*mEnv)->DeleteLocalRef(mEnv, jorderinfo);
	
    LocalReferenceHolder_Cleanup(&refs);
}

void Android_JNI_GetOsInfo(SDL_OsInfo* info)
{
	if (!info) {
		return;
	}
	SDL_memset(info, 0, sizeof(SDL_OsInfo));

	struct LocalReferenceHolder refs = LocalReferenceHolder_Setup(__FUNCTION__);
	jmethodID mid;
	JNIEnv* mEnv;

	mEnv = Android_JNI_GetEnv();
	if (!LocalReferenceHolder_Init(&refs, mEnv)) {
		LocalReferenceHolder_Cleanup(&refs);
		return;
	}

	jobject jListObj = (*mEnv)->CallStaticObjectMethod(mEnv, mActivityClass, midGetOsInfo);
	if (!jListObj) {
		SDL_Log("Android_JNI_GetOsInfo, jListObj is nullptr");
		return;
	}
	mid = (*mEnv)->GetMethodID(mEnv, (*mEnv)->GetObjectClass(mEnv, jListObj), "size", "()I");
	int count = (*mEnv)->CallIntMethod(mEnv, jListObj, mid);

	mid = (*mEnv)->GetMethodID(mEnv, (*mEnv)->GetObjectClass(mEnv, jListObj), "get", "(I)Ljava/lang/Object;");
	for (int at = 0; at < count; at ++) {
		jobject jInfoObj = (*mEnv)->CallObjectMethod(mEnv, jListObj, mid, at);
		if (!jInfoObj) {
			SDL_Log("Android_JNI_GetOsInfo, jInfoObj is nullptr");
			return;
		}
		jclass jInfoClass = (*mEnv)->GetObjectClass(mEnv, jInfoObj);

		// manufacturer
		jfieldID fid = (*mEnv)->GetFieldID(mEnv, jInfoClass, "manufacturer", "Ljava/lang/String;");
		jobject jstr = (*mEnv)->GetObjectField(mEnv, jInfoObj, fid);
		if (!jstr) {
			SDL_Log("Android_JNI_GetOsInfo, manufacturer, jstr is nullptr");
			return;
		}
		const char* utf8str = (*mEnv)->GetStringUTFChars(mEnv, jstr, 0);
		SDL_strlcpy(info->manufacturer, utf8str, sizeof(info->manufacturer));
		(*mEnv)->ReleaseStringUTFChars(mEnv, jstr, utf8str);

        // model
		fid = (*mEnv)->GetFieldID(mEnv, jInfoClass, "model", "Ljava/lang/String;");
		jstr = (*mEnv)->GetObjectField(mEnv, jInfoObj, fid);
		if (!jstr) {
			SDL_Log("Android_JNI_GetOsInfo, model, jstr is nullptr");
			return;
		}
		utf8str = (*mEnv)->GetStringUTFChars(mEnv, jstr, 0);
		SDL_strlcpy(info->model, utf8str, sizeof(info->model));
		(*mEnv)->ReleaseStringUTFChars(mEnv, jstr, utf8str);

		// display
		fid = (*mEnv)->GetFieldID(mEnv, jInfoClass, "display", "Ljava/lang/String;");
		jstr = (*mEnv)->GetObjectField(mEnv, jInfoObj, fid);
		if (!jstr) {
			SDL_Log("Android_JNI_GetOsInfo, display, jstr is nullptr");
			return;
		}
		utf8str = (*mEnv)->GetStringUTFChars(mEnv, jstr, 0);
		SDL_strlcpy(info->display, utf8str, sizeof(info->display));
		(*mEnv)->ReleaseStringUTFChars(mEnv, jstr, utf8str);

        // cpuid
		fid = (*mEnv)->GetFieldID(mEnv, jInfoClass, "cpuid", "Ljava/lang/String;");
		jstr = (*mEnv)->GetObjectField(mEnv, jInfoObj, fid);
		if (!jstr) {
			SDL_Log("Android_JNI_GetOsInfo, cpuid, jstr is nullptr");
			return;
		}
		utf8str = (*mEnv)->GetStringUTFChars(mEnv, jstr, 0);
		SDL_strlcpy(info->cpuid, utf8str, sizeof(info->cpuid));
		(*mEnv)->ReleaseStringUTFChars(mEnv, jstr, utf8str);

        // serialnumber
		fid = (*mEnv)->GetFieldID(mEnv, jInfoClass, "serialnumber", "Ljava/lang/String;");
		jstr = (*mEnv)->GetObjectField(mEnv, jInfoObj, fid);
		if (!jstr) {
			SDL_Log("Android_JNI_GetOsInfo, serialnumber, jstr is nullptr");
			return;
		}
		utf8str = (*mEnv)->GetStringUTFChars(mEnv, jstr, 0);
		SDL_strlcpy(info->serialnumber, utf8str, sizeof(info->serialnumber));
		(*mEnv)->ReleaseStringUTFChars(mEnv, jstr, utf8str);
	}
	
    LocalReferenceHolder_Cleanup(&refs);
}

SDL_bool Android_JNI_PrintText(const uint8_t* bytes, int size)
{
	if (size <= 0) {
		return SDL_TRUE;
	}

	struct LocalReferenceHolder refs = LocalReferenceHolder_Setup(__FUNCTION__);
	JNIEnv* mEnv;

	mEnv = Android_JNI_GetEnv();
	if (!LocalReferenceHolder_Init(&refs, mEnv)) {
		LocalReferenceHolder_Cleanup(&refs);
		return SDL_FALSE;
	}

	jbyteArray jarrText = (*mEnv)->NewByteArray(mEnv, size);
	(*mEnv)->SetByteArrayRegion(mEnv, jarrText, 0, size, (jbyte*)bytes);
    jboolean ret = (*mEnv)->CallStaticBooleanMethod(mEnv, mActivityClass, midPrintText, jarrText);
	(*mEnv)->DeleteLocalRef(mEnv, jarrText);
	
    LocalReferenceHolder_Cleanup(&refs);

	return ret;
}

void Android_EnableRelay(SDL_bool enable)
{
	struct LocalReferenceHolder refs = LocalReferenceHolder_Setup(__FUNCTION__);
	JNIEnv* mEnv;

	mEnv = Android_JNI_GetEnv();
	if (!LocalReferenceHolder_Init(&refs, mEnv)) {
		LocalReferenceHolder_Cleanup(&refs);
		return;
	}

    (*mEnv)->CallStaticVoidMethod(mEnv, mActivityClass, midEnableRelay, enable? JNI_TRUE: JNI_FALSE);
	
    LocalReferenceHolder_Cleanup(&refs);
}

void Android_TurnOnFlashlight(SDL_LightColor color)
{
	struct LocalReferenceHolder refs = LocalReferenceHolder_Setup(__FUNCTION__);
	JNIEnv* mEnv;

	mEnv = Android_JNI_GetEnv();
	if (!LocalReferenceHolder_Init(&refs, mEnv)) {
		LocalReferenceHolder_Cleanup(&refs);
		return;
	}

    (*mEnv)->CallStaticVoidMethod(mEnv, mActivityClass, midTurnOnFlashlight, color);
	
    LocalReferenceHolder_Cleanup(&refs);
}

void Android_TurnOnScreen(SDL_bool on)
{
	struct LocalReferenceHolder refs = LocalReferenceHolder_Setup(__FUNCTION__);
	JNIEnv* mEnv;

	mEnv = Android_JNI_GetEnv();
	if (!LocalReferenceHolder_Init(&refs, mEnv)) {
		LocalReferenceHolder_Cleanup(&refs);
		return;
	}

    (*mEnv)->CallStaticVoidMethod(mEnv, mActivityClass, midTurnOnScreen, on? JNI_TRUE: JNI_FALSE);
	
    LocalReferenceHolder_Cleanup(&refs);
}

void Android_SetBrightness(int brightness)
{
	struct LocalReferenceHolder refs = LocalReferenceHolder_Setup(__FUNCTION__);
	JNIEnv* mEnv;

	mEnv = Android_JNI_GetEnv();
	if (!LocalReferenceHolder_Init(&refs, mEnv)) {
		LocalReferenceHolder_Cleanup(&refs);
		return;
	}

    (*mEnv)->CallStaticVoidMethod(mEnv, mActivityClass, midSetBrightness, brightness);
	
    LocalReferenceHolder_Cleanup(&refs);
}

char* Android_JNI_CreateGUID(SDL_bool line)
{
	struct LocalReferenceHolder refs = LocalReferenceHolder_Setup(__FUNCTION__);
	JNIEnv* mEnv;

	mEnv = Android_JNI_GetEnv();
	if (!LocalReferenceHolder_Init(&refs, mEnv)) {
		LocalReferenceHolder_Cleanup(&refs);
		return NULL;
	}

	jobject guid_str = (*mEnv)->CallStaticObjectMethod(mEnv, mActivityClass, midCreateGUID, line? JNI_TRUE: JNI_FALSE);
    const char* guidUTF8 = (*mEnv)->GetStringUTFChars(mEnv, guid_str, 0);

	const int len = (int)SDL_strlen(guidUTF8);
	char* result = (char*)SDL_malloc(len + 1);
	SDL_memcpy(result, guidUTF8, len);
	result[len] = '\0';

    (*mEnv)->ReleaseStringUTFChars(mEnv, guid_str, guidUTF8);
	
    LocalReferenceHolder_Cleanup(&refs);
	return result;
}

double Android_GetDpiScale(void)
{
	struct LocalReferenceHolder refs = LocalReferenceHolder_Setup(__FUNCTION__);
	jmethodID mid;
	jobject context;
	JNIEnv* mEnv;

	mEnv = Android_JNI_GetEnv();
	if (!LocalReferenceHolder_Init(&refs, mEnv)) {
		LocalReferenceHolder_Cleanup(&refs);
		return 1;
	}

    // context = SDLActivity.getContext(); 
    mid = (*mEnv)->GetStaticMethodID(mEnv, mActivityClass,
            "getContext", "()Landroid/content/Context;");
	context = (*mEnv)->CallStaticObjectMethod(mEnv, mActivityClass, mid);

	double result = (*mEnv)->CallStaticDoubleMethod(mEnv, mActivityClass, midGetDpiScale, context);
    LocalReferenceHolder_Cleanup(&refs);
	return result;
}

int Android_GetStatusBarHeight(void)
{
	struct LocalReferenceHolder refs = LocalReferenceHolder_Setup(__FUNCTION__);
	jmethodID mid;
	jobject context;
	JNIEnv* mEnv;

	mEnv = Android_JNI_GetEnv();
	if (!LocalReferenceHolder_Init(&refs, mEnv)) {
		LocalReferenceHolder_Cleanup(&refs);
		return 1;
	}

    // context = SDLActivity.getContext(); 
    mid = (*mEnv)->GetStaticMethodID(mEnv, mActivityClass,
            "getContext", "()Landroid/content/Context;");
	context = (*mEnv)->CallStaticObjectMethod(mEnv, mActivityClass, mid);

	int result = (*mEnv)->CallStaticIntMethod(mEnv, mActivityClass, midGetStatusBarHeight, context);
    LocalReferenceHolder_Cleanup(&refs);
	return result;
}

int Android_GetNavigationHeight(void)
{
	struct LocalReferenceHolder refs = LocalReferenceHolder_Setup(__FUNCTION__);
	jmethodID mid;
	jobject context;
	JNIEnv* mEnv;

	mEnv = Android_JNI_GetEnv();
	if (!LocalReferenceHolder_Init(&refs, mEnv)) {
		LocalReferenceHolder_Cleanup(&refs);
		return 1;
	}

    // context = SDLActivity.getContext(); 
    mid = (*mEnv)->GetStaticMethodID(mEnv, mActivityClass,
            "getContext", "()Landroid/content/Context;");
	context = (*mEnv)->CallStaticObjectMethod(mEnv, mActivityClass, mid);

	int result = (*mEnv)->CallStaticIntMethod(mEnv, mActivityClass, midGetNavigationHeight, context);
    LocalReferenceHolder_Cleanup(&refs);
	return result;
}

void Android_EnableStatusBar(SDL_bool enable)
{
	struct LocalReferenceHolder refs = LocalReferenceHolder_Setup(__FUNCTION__);
	jmethodID mid;
	jobject context;
	JNIEnv* mEnv;

	mEnv = Android_JNI_GetEnv();
	if (!LocalReferenceHolder_Init(&refs, mEnv)) {
		LocalReferenceHolder_Cleanup(&refs);
		return;
	}

    // context = SDLActivity.getContext(); 
    mid = (*mEnv)->GetStaticMethodID(mEnv, mActivityClass,
            "getContext", "()Landroid/content/Context;");
	context = (*mEnv)->CallStaticObjectMethod(mEnv, mActivityClass, mid);

	(*mEnv)->CallStaticVoidMethod(mEnv, mActivityClass, midEnableStatusBar, context, enable? JNI_TRUE: JNI_FALSE);
    LocalReferenceHolder_Cleanup(&refs);
}

void Android_SetStatusBarStyle(SDL_bool white_font)
{
	struct LocalReferenceHolder refs = LocalReferenceHolder_Setup(__FUNCTION__);
	JNIEnv* mEnv;

	mEnv = Android_JNI_GetEnv();
	if (!LocalReferenceHolder_Init(&refs, mEnv)) {
		LocalReferenceHolder_Cleanup(&refs);
		return;
	}

	(*mEnv)->CallStaticVoidMethod(mEnv, mActivityClass, midSetStatusBarColor, white_font? JNI_TRUE: JNI_FALSE);
    LocalReferenceHolder_Cleanup(&refs);
}

SDL_bool Android_JNI_OrbbecCreateContext(void)
{
    struct LocalReferenceHolder refs = LocalReferenceHolder_Setup(__FUNCTION__);
	JNIEnv* mEnv;
	
	mEnv = Android_JNI_GetEnv();
	if (!LocalReferenceHolder_Init(&refs, mEnv)) {
		LocalReferenceHolder_Cleanup(&refs);
		return SDL_FALSE;
	}

    jboolean jret = (*mEnv)->CallStaticBooleanMethod(mEnv, mActivityClass, midOrbbecCreateContext);
    LocalReferenceHolder_Cleanup(&refs);
    return (jret == JNI_TRUE) ? SDL_TRUE : SDL_FALSE;
}

void Android_JNI_OrbbecDestroyContext(void)
{
    struct LocalReferenceHolder refs = LocalReferenceHolder_Setup(__FUNCTION__);
	JNIEnv* mEnv;
	
	mEnv = Android_JNI_GetEnv();
	if (!LocalReferenceHolder_Init(&refs, mEnv)) {
		LocalReferenceHolder_Cleanup(&refs);
		return;
	}

    (*mEnv)->CallStaticVoidMethod(mEnv, mActivityClass, midOrbbecDestroyContext);

    LocalReferenceHolder_Cleanup(&refs);
}

// wifi
uint32_t Android_JNI_WifiGetFlags(void)
{
    struct LocalReferenceHolder refs = LocalReferenceHolder_Setup(__FUNCTION__);
	JNIEnv* mEnv;
	
	mEnv = Android_JNI_GetEnv();
	if (!LocalReferenceHolder_Init(&refs, mEnv)) {
		LocalReferenceHolder_Cleanup(&refs);
		return 0;
	}

    jint jret = (*mEnv)->CallStaticIntMethod(mEnv, mActivityClass, midWifiGetFlags);

    LocalReferenceHolder_Cleanup(&refs);
    return jret;
}

void Android_JNI_WifiSetEnable(SDL_bool enable)
{
    struct LocalReferenceHolder refs = LocalReferenceHolder_Setup(__FUNCTION__);
	JNIEnv* mEnv;
	
	mEnv = Android_JNI_GetEnv();
	if (!LocalReferenceHolder_Init(&refs, mEnv)) {
		LocalReferenceHolder_Cleanup(&refs);
		return;
	}

    (*mEnv)->CallStaticVoidMethod(mEnv, mActivityClass, midWifiSetEnable, enable? JNI_TRUE: JNI_FALSE);

    LocalReferenceHolder_Cleanup(&refs);
}

int Android_JNI_WifiGetScanResults(SDL_WifiScanResult** results)
{
	struct LocalReferenceHolder refs = LocalReferenceHolder_Setup(__FUNCTION__);
	jmethodID mid;
	JNIEnv* mEnv;

    *results = NULL;

	mEnv = Android_JNI_GetEnv();
	if (!LocalReferenceHolder_Init(&refs, mEnv)) {
		LocalReferenceHolder_Cleanup(&refs);
		return 0;
	}

	jobject jListObj = (*mEnv)->CallStaticObjectMethod(mEnv, mActivityClass, midWifiGetScanResults);
	if (!jListObj) {
		SDL_Log("Android_JNI_WifiGetScanResults, jListObj is nullptr");
		return 0;
	}
	mid = (*mEnv)->GetMethodID(mEnv, (*mEnv)->GetObjectClass(mEnv, jListObj), "size", "()I");
	int count = (*mEnv)->CallIntMethod(mEnv, jListObj, mid);
    if (count == 0) {
        return 0;
    }

	mid = (*mEnv)->GetMethodID(mEnv, (*mEnv)->GetObjectClass(mEnv, jListObj), "get", "(I)Ljava/lang/Object;");
    SDL_WifiScanResult* ptr = SDL_malloc(sizeof(SDL_WifiScanResult) * count);
    SDL_memset(ptr, 0, sizeof(SDL_WifiScanResult) * count);

    int valids = 0;
	for (int at = 0; at < count; at ++) {
		SDL_WifiScanResult* result = ptr + valids;
		jobject jInfoObj = (*mEnv)->CallObjectMethod(mEnv, jListObj, mid, at);
		if (!jInfoObj) {
			SDL_Log("Android_JNI_WifiGetScanResults, jInfoObj is nullptr");
			continue;
		}
		jclass jInfoClass = (*mEnv)->GetObjectClass(mEnv, jInfoObj);

        // ssid
		jfieldID fid = (*mEnv)->GetFieldID(mEnv, jInfoClass, "ssid", "Ljava/lang/String;");
		jobject jstr = (*mEnv)->GetObjectField(mEnv, jInfoObj, fid);
		if (!jstr) {
			SDL_Log("Android_JNI_WifiGetScanResults, ssid, jstr is nullptr");
			continue;
		}
		const char* utf8str = (*mEnv)->GetStringUTFChars(mEnv, jstr, 0);
		SDL_strlcpy(result->ssid, utf8str, sizeof(result->ssid));
		(*mEnv)->ReleaseStringUTFChars(mEnv, jstr, utf8str);

		// rssi
		fid = (*mEnv)->GetFieldID(mEnv, jInfoClass, "rssi", "I");
		result->rssi = (*mEnv)->GetIntField(mEnv, jInfoObj, fid);

		// flags
		fid = (*mEnv)->GetFieldID(mEnv, jInfoClass, "flags", "I");
		result->flags = (*mEnv)->GetIntField(mEnv, jInfoObj, fid);

		valids ++;
	}
    LocalReferenceHolder_Cleanup(&refs);

    if (valids != 0) {
        *results = ptr;
    } else {
        SDL_free(ptr);
    }
	return valids;
}

SDL_bool Android_JNI_WifiConnect(const char* ssid, const char* password)
{
    struct LocalReferenceHolder refs = LocalReferenceHolder_Setup(__FUNCTION__);
	JNIEnv* mEnv;
	
    if (ssid == NULL || ssid[0] == '\0' || password == NULL || password[0] == '\0') {
        SDL_Log("Android_JNI_WifiConnect, fail, ssid, password must not be empty, fail");
        return SDL_FALSE;
    }

	mEnv = Android_JNI_GetEnv();
	if (!LocalReferenceHolder_Init(&refs, mEnv)) {
		LocalReferenceHolder_Cleanup(&refs);
		return SDL_FALSE;
	}

	jstring jssid = (jstring)((*mEnv)->NewStringUTF(mEnv, ssid));
    jstring jpassword = (jstring)((*mEnv)->NewStringUTF(mEnv, password));
    jboolean jret = (*mEnv)->CallStaticBooleanMethod(mEnv, mActivityClass, midWifiConnect, jssid, jpassword);

	(*mEnv)->DeleteLocalRef(mEnv, jssid);
    (*mEnv)->DeleteLocalRef(mEnv, jpassword);
    LocalReferenceHolder_Cleanup(&refs);
    
    return jret == JNI_TRUE? SDL_TRUE: SDL_FALSE;
}

SDL_bool Android_JNI_WifiRemove(const char* ssid)
{
    struct LocalReferenceHolder refs = LocalReferenceHolder_Setup(__FUNCTION__);
	JNIEnv* mEnv;
	
    if (ssid == NULL || ssid[0] == '\0') {
        SDL_Log("Android_JNI_WifiConnect, fail, ssid must not be empty, fail");
        return SDL_FALSE;
    }

	mEnv = Android_JNI_GetEnv();
	if (!LocalReferenceHolder_Init(&refs, mEnv)) {
		LocalReferenceHolder_Cleanup(&refs);
		return SDL_FALSE;
	}

	jstring jssid = (jstring)((*mEnv)->NewStringUTF(mEnv, ssid));
    jboolean jret = (*mEnv)->CallStaticBooleanMethod(mEnv, mActivityClass, midWifiRemove, jssid);

	(*mEnv)->DeleteLocalRef(mEnv, jssid);
    LocalReferenceHolder_Cleanup(&refs);

    return jret == JNI_TRUE? SDL_TRUE: SDL_FALSE;
}

// ble behaver
SDL_bool Android_JNI_BleInitialize(void)
{
	struct LocalReferenceHolder refs = LocalReferenceHolder_Setup(__FUNCTION__);
	jmethodID mid;
	jobject context;
	JNIEnv* mEnv;

	mEnv = Android_JNI_GetEnv();
	if (!LocalReferenceHolder_Init(&refs, mEnv)) {
		LocalReferenceHolder_Cleanup(&refs);
		return SDL_FALSE;
	}

    // context = SDLActivity.getContext(); 
    mid = (*mEnv)->GetStaticMethodID(mEnv, mActivityClass,
            "getContext","()Landroid/content/Context;");
    context = (*mEnv)->CallStaticObjectMethod(mEnv, mActivityClass, mid);

	jboolean retval = (*mEnv)->CallStaticBooleanMethod(mEnv, mActivityClass, midBleInitCenter, context);

    LocalReferenceHolder_Cleanup(&refs);
    return retval == JNI_TRUE? SDL_TRUE: SDL_FALSE;
}

void Android_JNI_BleScanPeripherals(const char* uuid)
{
	struct LocalReferenceHolder refs = LocalReferenceHolder_Setup(__FUNCTION__);
	jmethodID mid;
	jobject context;
	jstring jstr;
	JNIEnv* mEnv;
	
	mEnv = Android_JNI_GetEnv();
	if (!LocalReferenceHolder_Init(&refs, mEnv)) {
		LocalReferenceHolder_Cleanup(&refs);
		return;
	}

    SDL_Log("Android_JNI_BleScanPeripherals--- uuid: %s", uuid != NULL? uuid: "<nill>");

    // context = SDLActivity.getContext(); 
    mid = (*mEnv)->GetStaticMethodID(mEnv, mActivityClass,
            "getContext","()Landroid/content/Context;");
    context = (*mEnv)->CallStaticObjectMethod(mEnv, mActivityClass, mid);

	jstr = (jstring)((*mEnv)->NewStringUTF(mEnv, uuid));
    (*mEnv)->CallStaticVoidMethod(mEnv, mActivityClass, midBleScanPeripherals, context, jstr);

	(*mEnv)->DeleteLocalRef(mEnv, jstr);
    LocalReferenceHolder_Cleanup(&refs);

    SDL_Log("---Android_JNI_BleScanPeripherals, X uuid: %s", uuid != NULL? uuid: "<nill>");
}

void Android_JNI_BleStopScanPeripherals(void)
{
	struct LocalReferenceHolder refs = LocalReferenceHolder_Setup(__FUNCTION__);
	jmethodID mid;
	jobject context;
	JNIEnv* mEnv;

	mEnv = Android_JNI_GetEnv();
	if (!LocalReferenceHolder_Init(&refs, mEnv)) {
		LocalReferenceHolder_Cleanup(&refs);
		return;
	}

    // context = SDLActivity.getContext(); 
    mid = (*mEnv)->GetStaticMethodID(mEnv, mActivityClass,
            "getContext","()Landroid/content/Context;");
    context = (*mEnv)->CallStaticObjectMethod(mEnv, mActivityClass, mid);

    (*mEnv)->CallStaticVoidMethod(mEnv, mActivityClass, midBleStopScanPeripherals, context);

    LocalReferenceHolder_Cleanup(&refs);
}

void Android_JNI_BleConnectPeripheral(const char* address)
{
	struct LocalReferenceHolder refs = LocalReferenceHolder_Setup(__FUNCTION__);
	jstring jstr;
	JNIEnv* mEnv;
	
    if (address == NULL || address[0] == '\0') {
        SDL_Log("Android_JNI_BleConnectPeripheral, fail, address must not be empty, fail");
        return;
    }

	mEnv = Android_JNI_GetEnv();
	if (!LocalReferenceHolder_Init(&refs, mEnv)) {
		LocalReferenceHolder_Cleanup(&refs);
		return;
	}

    SDL_Log("Android_JNI_BleConnectPeripheral--- address: %s", address);

	jstr = (jstring)((*mEnv)->NewStringUTF(mEnv, address));
    (*mEnv)->CallStaticVoidMethod(mEnv, mActivityClass, midBleConnectPeripheral, jstr);

	(*mEnv)->DeleteLocalRef(mEnv, jstr);
    LocalReferenceHolder_Cleanup(&refs);

    SDL_Log("---Android_JNI_BleConnectPeripheral, X address: %s", address);
}

void Android_JNI_BleDisconnectPeripheral(const char* address)
{
	struct LocalReferenceHolder refs = LocalReferenceHolder_Setup(__FUNCTION__);
	jstring jstr = NULL;
	JNIEnv* mEnv;
	
    if (address == NULL) {
        SDL_Log("'address == NULL', it is special case: make sure close 'pending' connect");

    } else if (address[0] == '\0') {
        SDL_Log("Android_JNI_BleDisconnectPeripheral, fail, address must not be empty, fail");
        return;
    }

	mEnv = Android_JNI_GetEnv();
	if (!LocalReferenceHolder_Init(&refs, mEnv)) {
		LocalReferenceHolder_Cleanup(&refs);
		return;
	}

    SDL_Log("Android_JNI_BleDisconnectPeripheral--- address: %s", address);

    if (address != NULL) {
	    jstr = (jstring)((*mEnv)->NewStringUTF(mEnv, address));
    }
    (*mEnv)->CallStaticVoidMethod(mEnv, mActivityClass, midBleDisconnectPeripheral, jstr);

    if (jstr != NULL) {
	    (*mEnv)->DeleteLocalRef(mEnv, jstr);
    }
    LocalReferenceHolder_Cleanup(&refs);

    SDL_Log("---Android_JNI_BleDisconnectPeripheral, X address: %s", address);
}

void Android_JNI_BleDiscoverServices(const char* address)
{
	struct LocalReferenceHolder refs = LocalReferenceHolder_Setup(__FUNCTION__);
	jstring jstr;
	JNIEnv* mEnv;
	
    if (address == NULL || address[0] == '\0') {
        SDL_Log("Android_JNI_BleDiscoverServices, fail, address must not be empty, fail");
        return;
    }

	mEnv = Android_JNI_GetEnv();
	if (!LocalReferenceHolder_Init(&refs, mEnv)) {
		LocalReferenceHolder_Cleanup(&refs);
		return;
	}

	jstr = (jstring)((*mEnv)->NewStringUTF(mEnv, address));
    (*mEnv)->CallStaticVoidMethod(mEnv, mActivityClass, midBleDiscoverServices, jstr);

	(*mEnv)->DeleteLocalRef(mEnv, jstr);
    LocalReferenceHolder_Cleanup(&refs);
}

void Android_JNI_BleClearCache(const char* address)
{
	struct LocalReferenceHolder refs = LocalReferenceHolder_Setup(__FUNCTION__);
	jstring jstr;
	JNIEnv* mEnv;
	
    if (address == NULL || address[0] == '\0') {
        SDL_Log("Android_JNI_BleClearCache, fail, address must not be empty, fail");
        return;
    }

	mEnv = Android_JNI_GetEnv();
	if (!LocalReferenceHolder_Init(&refs, mEnv)) {
		LocalReferenceHolder_Cleanup(&refs);
		return;
	}

	jstr = (jstring)((*mEnv)->NewStringUTF(mEnv, address));
    (*mEnv)->CallStaticVoidMethod(mEnv, mActivityClass, midBleClearCache, jstr);

	(*mEnv)->DeleteLocalRef(mEnv, jstr);
    LocalReferenceHolder_Cleanup(&refs);
}

void Android_JNI_BleNotifyCharacteristic(const char* address, const char* service, const char* characteristic, SDL_bool enable)
{
    struct LocalReferenceHolder refs = LocalReferenceHolder_Setup(__FUNCTION__);
	JNIEnv* mEnv;
	
    if (address == NULL || address[0] == '\0' || service == NULL || service[0] == '\0' || characteristic == NULL || characteristic[0] == '\0') {
        SDL_Log("Android_JNI_BleNotifyCharacteristic, fail, address, service, characteristic must not be empty, fail");
        return;
    }

	mEnv = Android_JNI_GetEnv();
	if (!LocalReferenceHolder_Init(&refs, mEnv)) {
		LocalReferenceHolder_Cleanup(&refs);
		return;
	}

	jstring jaddress = (jstring)((*mEnv)->NewStringUTF(mEnv, address));
    jstring jservice = (jstring)((*mEnv)->NewStringUTF(mEnv, service));
    jstring jcharacteristic = (jstring)((*mEnv)->NewStringUTF(mEnv, characteristic));
    (*mEnv)->CallStaticVoidMethod(mEnv, mActivityClass, midBleNotifyCharacteristic, jaddress, jservice, jcharacteristic, enable? JNI_TRUE: JNI_FALSE);

	(*mEnv)->DeleteLocalRef(mEnv, jaddress);
    (*mEnv)->DeleteLocalRef(mEnv, jservice);
    (*mEnv)->DeleteLocalRef(mEnv, jcharacteristic);
    LocalReferenceHolder_Cleanup(&refs);
}

void Android_JNI_BleReadCharacteristic(const char* address, const char* service, const char* characteristic)
{
    struct LocalReferenceHolder refs = LocalReferenceHolder_Setup(__FUNCTION__);
	JNIEnv* mEnv;
	
    if (address == NULL || address[0] == '\0' || service == NULL || service[0] == '\0' || characteristic == NULL || characteristic[0] == '\0') {
        SDL_Log("Android_JNI_BleReadCharacteristic, fail, address, service, characteristic must not be empty, fail");
        return;
    }

	mEnv = Android_JNI_GetEnv();
	if (!LocalReferenceHolder_Init(&refs, mEnv)) {
		LocalReferenceHolder_Cleanup(&refs);
		return;
	}

	jstring jaddress = (jstring)((*mEnv)->NewStringUTF(mEnv, address));
    jstring jservice = (jstring)((*mEnv)->NewStringUTF(mEnv, service));
    jstring jcharacteristic = (jstring)((*mEnv)->NewStringUTF(mEnv, characteristic));
    (*mEnv)->CallStaticVoidMethod(mEnv, mActivityClass, midBleReadCharacteristic, jaddress, jservice, jcharacteristic);

	(*mEnv)->DeleteLocalRef(mEnv, jaddress);
    (*mEnv)->DeleteLocalRef(mEnv, jservice);
    (*mEnv)->DeleteLocalRef(mEnv, jcharacteristic);
    LocalReferenceHolder_Cleanup(&refs);
}

void Android_JNI_BleWriteCharacteristic(const char* address, const char* service, const char* characteristic, const unsigned char* data, int len)
{
    struct LocalReferenceHolder refs = LocalReferenceHolder_Setup(__FUNCTION__);
	JNIEnv* mEnv;
	
    if (address == NULL || address[0] == '\0' || service == NULL || service[0] == '\0' || characteristic == NULL || characteristic[0] == '\0') {
        SDL_Log("Android_JNI_BleWriteCharacteristic, fail, address, service, characteristic must not be empty, fail");
        return;
    }
    if (data == NULL || len <= 0) {
        SDL_Log("Android_JNI_BleWriteCharacteristic, fail, data: %p, len: %i", data, len);
        return;
    }

	mEnv = Android_JNI_GetEnv();
	if (!LocalReferenceHolder_Init(&refs, mEnv)) {
		LocalReferenceHolder_Cleanup(&refs);
		return;
	}

    SDL_Log("Android_JNI_BleWriteCharacteristic--- address: %s, len: %i", address, len);

	jstring jaddress = (jstring)((*mEnv)->NewStringUTF(mEnv, address));
    jstring jservice = (jstring)((*mEnv)->NewStringUTF(mEnv, service));
    jstring jcharacteristic = (jstring)((*mEnv)->NewStringUTF(mEnv, characteristic));
    jbyteArray dataLocal = (*mEnv)->NewByteArray(mEnv, len);
	(*mEnv)->SetByteArrayRegion(mEnv, dataLocal, 0, len, (const jbyte *)data);
    (*mEnv)->CallStaticVoidMethod(mEnv, mActivityClass, midBleWriteCharacteristic, jaddress, jservice, jcharacteristic, dataLocal);

    (*mEnv)->DeleteLocalRef(mEnv, dataLocal);
	(*mEnv)->DeleteLocalRef(mEnv, jaddress);
    (*mEnv)->DeleteLocalRef(mEnv, jservice);
    (*mEnv)->DeleteLocalRef(mEnv, jcharacteristic);
    LocalReferenceHolder_Cleanup(&refs);

    SDL_Log("---Android_JNI_BleWriteCharacteristic, X address: %s", address);
}

void Android_JNI_PBleStartAdvertising(const char* service_uuid16, const char* name, int manufacturer_id, const uint8_t* manufacturer_data, int size)
{
	struct LocalReferenceHolder refs = LocalReferenceHolder_Setup(__FUNCTION__);
	jmethodID mid;
	jobject context;
    jstring jservice_uuid16_str;
    jstring jname_str;
	JNIEnv* mEnv;

    // service_uuid16 must not NULL and size is 4.
    if (service_uuid16 == NULL || SDL_strlen(service_uuid16) != 4) {
        SDL_Log("Android_JNI_PBleStartAdvertising fail, service_uuid16 must not be null and length is 4");
        return;
    }

	mEnv = Android_JNI_GetEnv();
	if (!LocalReferenceHolder_Init(&refs, mEnv)) {
		LocalReferenceHolder_Cleanup(&refs);
		return;
	}

    mid = (*mEnv)->GetStaticMethodID(mEnv, mActivityClass,
            "getContext","()Landroid/content/Context;");
    context = (*mEnv)->CallStaticObjectMethod(mEnv, mActivityClass, mid);

    jservice_uuid16_str = (jstring)((*mEnv)->NewStringUTF(mEnv, service_uuid16));
    if (name != NULL) {
        jname_str = (jstring)((*mEnv)->NewStringUTF(mEnv, name));
    } else {
        jname_str = NULL;
    }

    jbyteArray dataLocal = NULL;
    if (size != 0) {
        dataLocal = (*mEnv)->NewByteArray(mEnv, size);
        (*mEnv)->SetByteArrayRegion(mEnv, dataLocal, 0, size, (const jbyte *)manufacturer_data);
    }
	(*mEnv)->CallStaticVoidMethod(mEnv, mActivityClass, midPBleStartAdvertising, context, jservice_uuid16_str, jname_str, manufacturer_id, dataLocal);

    (*mEnv)->DeleteLocalRef(mEnv, dataLocal);
    if (jname_str != NULL) {
        (*mEnv)->DeleteLocalRef(mEnv, jname_str);
    }
    (*mEnv)->DeleteLocalRef(mEnv, jservice_uuid16_str);
    
    LocalReferenceHolder_Cleanup(&refs);
}

void Android_JNI_PBleStopAdvertising(void)
{
	struct LocalReferenceHolder refs = LocalReferenceHolder_Setup(__FUNCTION__);
	jmethodID mid;
	jobject context;
	JNIEnv* mEnv;

	mEnv = Android_JNI_GetEnv();
	if (!LocalReferenceHolder_Init(&refs, mEnv)) {
		LocalReferenceHolder_Cleanup(&refs);
		return;
	}

    mid = (*mEnv)->GetStaticMethodID(mEnv, mActivityClass,
            "getContext","()Landroid/content/Context;");
    context = (*mEnv)->CallStaticObjectMethod(mEnv, mActivityClass, mid);

	(*mEnv)->CallStaticVoidMethod(mEnv, mActivityClass, midPBleStopAdvertising, context);

    LocalReferenceHolder_Cleanup(&refs);
}

SDL_bool Android_JNI_PBleIsAdvertising(void)
{
	struct LocalReferenceHolder refs = LocalReferenceHolder_Setup(__FUNCTION__);
	jmethodID mid;
	jobject context;
	JNIEnv* mEnv;

	mEnv = Android_JNI_GetEnv();
	if (!LocalReferenceHolder_Init(&refs, mEnv)) {
		LocalReferenceHolder_Cleanup(&refs);
		return SDL_FALSE;
	}

    mid = (*mEnv)->GetStaticMethodID(mEnv, mActivityClass,
            "getContext","()Landroid/content/Context;");
    context = (*mEnv)->CallStaticObjectMethod(mEnv, mActivityClass, mid);

	jboolean retval = (*mEnv)->CallStaticBooleanMethod(mEnv, mActivityClass, midPBleIsAdvertising, context);

    LocalReferenceHolder_Cleanup(&refs);

	return (retval == JNI_TRUE) ? SDL_TRUE : SDL_FALSE;
}

void Android_JNI_PBleWriteCharacteristic(const char* uuid, const uint8_t* data, int size)
{
	struct LocalReferenceHolder refs = LocalReferenceHolder_Setup(__FUNCTION__);
	jmethodID mid;
	jobject context;
    jstring jstr;
	JNIEnv* mEnv;

	mEnv = Android_JNI_GetEnv();
	if (!LocalReferenceHolder_Init(&refs, mEnv)) {
		LocalReferenceHolder_Cleanup(&refs);
		return;
	}

    mid = (*mEnv)->GetStaticMethodID(mEnv, mActivityClass,
            "getContext","()Landroid/content/Context;");
    context = (*mEnv)->CallStaticObjectMethod(mEnv, mActivityClass, mid);

    jstr = (jstring)((*mEnv)->NewStringUTF(mEnv, uuid));
    jbyteArray dataLocal = (*mEnv)->NewByteArray(mEnv, size);
	(*mEnv)->SetByteArrayRegion(mEnv, dataLocal, 0, size, (const jbyte *)data);
	(*mEnv)->CallStaticVoidMethod(mEnv, mActivityClass, midPBleWriteCharacteristic, context, jstr, dataLocal);

    (*mEnv)->DeleteLocalRef(mEnv, dataLocal);
    (*mEnv)->DeleteLocalRef(mEnv, jstr);
    LocalReferenceHolder_Cleanup(&refs);
}

void Android_JNI_PBleCancelConnection(void)
{
	struct LocalReferenceHolder refs = LocalReferenceHolder_Setup(__FUNCTION__);
	jmethodID mid;
	jobject context;
	JNIEnv* mEnv;

	mEnv = Android_JNI_GetEnv();
	if (!LocalReferenceHolder_Init(&refs, mEnv)) {
		LocalReferenceHolder_Cleanup(&refs);
		return;
	}

    mid = (*mEnv)->GetStaticMethodID(mEnv, mActivityClass,
            "getContext","()Landroid/content/Context;");
    context = (*mEnv)->CallStaticObjectMethod(mEnv, mActivityClass, mid);

	(*mEnv)->CallStaticVoidMethod(mEnv, mActivityClass, midPBleCancelConnection, context);

    LocalReferenceHolder_Cleanup(&refs);
}

#endif /* __ANDROID__ */

/* vi: set ts=4 sw=4 expandtab: */
