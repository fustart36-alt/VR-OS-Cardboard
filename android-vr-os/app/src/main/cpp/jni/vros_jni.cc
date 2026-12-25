#include <jni.h>
#include <vector>
#include <string>
#include <cstdint>
#include "engine/cardboard_vr_engine.h"

namespace {

inline vros::CardboardVrEngine* FromHandle(jlong handle) {
  return reinterpret_cast<vros::CardboardVrEngine*>(handle);
}

}  // namespace

extern "C" {

JNIEXPORT jlong JNICALL
Java_com_vros_app_VrNativeBridge_nativeOnCreate(
    JNIEnv* env,
    jobject /* thiz */,
    jobject activity) {
  JavaVM* vm = nullptr;
  env->GetJavaVM(&vm);
  auto* engine = new vros::CardboardVrEngine(vm, activity);
  return reinterpret_cast<jlong>(engine);
}

JNIEXPORT void JNICALL
Java_com_vros_app_VrNativeBridge_nativeOnDestroy(
    JNIEnv* /* env */,
    jobject /* thiz */,
    jlong handle) {
  delete FromHandle(handle);
}

JNIEXPORT void JNICALL
Java_com_vros_app_VrNativeBridge_nativeOnSurfaceCreated(
    JNIEnv* /* env */,
    jobject /* thiz */,
    jlong handle) {
  if (auto* engine = FromHandle(handle)) {
    engine->OnSurfaceCreated();
  }
}

JNIEXPORT void JNICALL
Java_com_vros_app_VrNativeBridge_nativeOnSurfaceChanged(
    JNIEnv* /* env */,
    jobject /* thiz */,
    jlong handle,
    jint width,
    jint height) {
  if (auto* engine = FromHandle(handle)) {
    engine->OnSurfaceChanged(width, height);
  }
}

JNIEXPORT jint JNICALL
Java_com_vros_app_VrNativeBridge_nativeOnDrawFrame(
    JNIEnv* /* env */,
    jobject /* thiz */,
    jlong handle) {
  if (auto* engine = FromHandle(handle)) {
    return engine->OnDrawFrame();
  }
  return 0;
}

JNIEXPORT void JNICALL
Java_com_vros_app_VrNativeBridge_nativeOnPause(
    JNIEnv* /* env */,
    jobject /* thiz */,
    jlong handle) {
  if (auto* engine = FromHandle(handle)) {
    engine->OnPause();
  }
}

JNIEXPORT void JNICALL
Java_com_vros_app_VrNativeBridge_nativeOnResume(
    JNIEnv* /* env */,
    jobject /* thiz */,
    jlong handle) {
  if (auto* engine = FromHandle(handle)) {
    engine->OnResume();
  }
}

JNIEXPORT void JNICALL
Java_com_vros_app_VrNativeBridge_nativeOnTrigger(
    JNIEnv* /* env */,
    jobject /* thiz */,
    jlong handle) {
  if (auto* engine = FromHandle(handle)) {
    engine->OnTriggerEvent();
  }
}

JNIEXPORT void JNICALL
Java_com_vros_app_VrNativeBridge_nativeOnBack(
    JNIEnv* /* env */,
    jobject /* thiz */,
    jlong handle) {
  if (auto* engine = FromHandle(handle)) {
    engine->OnBackPressed();
  }
}

JNIEXPORT void JNICALL
Java_com_vros_app_VrNativeBridge_nativeRecenter(
    JNIEnv* /* env */,
    jobject /* thiz */,
    jlong handle) {
  if (auto* engine = FromHandle(handle)) {
    engine->RecenterHead();
  }
}

JNIEXPORT void JNICALL
Java_com_vros_app_VrNativeBridge_nativeScanCardboardQr(
    JNIEnv* /* env */,
    jobject /* thiz */,
    jlong handle) {
  if (auto* engine = FromHandle(handle)) {
    engine->LaunchCardboardQrScanner();
  }
}

JNIEXPORT void JNICALL
Java_com_vros_app_VrNativeBridge_nativeSetCalibration(
    JNIEnv* /* env */,
    jobject /* thiz */,
    jlong handle,
    jfloat ipd_offset_mm,
    jfloat menu_scale) {
  if (auto* engine = FromHandle(handle)) {
    engine->SetCalibration(ipd_offset_mm, menu_scale);
  }
}

JNIEXPORT jfloat JNICALL
Java_com_vros_app_VrNativeBridge_nativeGetIpdOffsetMm(
    JNIEnv* /* env */,
    jobject /* thiz */,
    jlong handle) {
  if (auto* engine = FromHandle(handle)) {
    return engine->GetIpdOffsetMm();
  }
  return 0.0f;
}

JNIEXPORT jfloat JNICALL
Java_com_vros_app_VrNativeBridge_nativeGetMenuScale(
    JNIEnv* /* env */,
    jobject /* thiz */,
    jlong handle) {
  if (auto* engine = FromHandle(handle)) {
    return engine->GetMenuScale();
  }
  return 1.0f;
}

JNIEXPORT jint JNICALL
Java_com_vros_app_VrNativeBridge_nativeGetActiveSection(
    JNIEnv* /* env */,
    jobject /* thiz */,
    jlong handle) {
  if (auto* engine = FromHandle(handle)) {
    return engine->GetActiveSectionId();
  }
  return 0;
}

JNIEXPORT jboolean JNICALL
Java_com_vros_app_VrNativeBridge_nativeHasSavedQrProfile(
    JNIEnv* /* env */,
    jobject /* thiz */,
    jlong handle) {
  if (auto* engine = FromHandle(handle)) {
    return engine->HasSavedCardboardProfile() ? JNI_TRUE : JNI_FALSE;
  }
  return JNI_FALSE;
}

JNIEXPORT void JNICALL
Java_com_vros_app_VrNativeBridge_nativeSetHandLandmarks(
    JNIEnv* env, jobject, jlong handle, jfloatArray values) {
  auto* engine = FromHandle(handle);
  if (!engine || !values) return;
  jsize count = env->GetArrayLength(values);
  std::vector<jfloat> points(count);
  if (count > 0) {
    env->GetFloatArrayRegion(values, 0, count, points.data());
    if (env->ExceptionCheck()) {
      env->ExceptionClear();
      return;
    }
  }
  engine->SetHandLandmarks(points.data(), count);
}

JNIEXPORT jstring JNICALL
Java_com_vros_app_VrNativeBridge_nativePollWebEvent(JNIEnv* env, jobject, jlong handle) {
  auto* engine = FromHandle(handle);
  if (!engine) return nullptr;
  std::string ev;
  if (!engine->PollWebEvent(&ev)) return nullptr;
  return env->NewStringUTF(ev.c_str());
}

JNIEXPORT void JNICALL
Java_com_vros_app_VrNativeBridge_nativeUploadTexture(
    JNIEnv* env,
    jobject /* thiz */,
    jlong handle,
    jint slot_id,
    jint width,
    jint height,
    jbyteArray rgba_bytes) {
  auto* engine = FromHandle(handle);
  if (engine == nullptr || rgba_bytes == nullptr) return;

  jbyte* pixels = env->GetByteArrayElements(rgba_bytes, nullptr);
  if (pixels != nullptr) {
    engine->UploadPanelTexture(
        slot_id,
        width,
        height,
        reinterpret_cast<const uint8_t*>(pixels));
    env->ReleaseByteArrayElements(rgba_bytes, pixels, JNI_ABORT);
  }
}

JNIEXPORT void JNICALL
Java_com_vros_app_VrNativeBridge_nativeSetTouchControls(
    JNIEnv*, jobject, jlong handle, jfloat jx, jfloat jy, jint buttons, jboolean visible) {
  if (auto* engine = FromHandle(handle)) engine->SetTouchControls(jx, jy, buttons, visible == JNI_TRUE);
}

JNIEXPORT void JNICALL
Java_com_vros_app_VrNativeBridge_nativeSetAppearance(JNIEnv*, jobject, jlong handle, jint fur, jint chest) {
  if (auto* engine = FromHandle(handle)) engine->SetAppearance(fur, chest);
}

}  // extern "C"
