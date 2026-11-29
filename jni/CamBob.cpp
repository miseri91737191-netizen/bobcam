// CamBob v5 - usa CCamera::CamShake del juego
#include <mod/amlmod.h>
#include <android/log.h>
#include <stdio.h>
#include <stdarg.h>
#include <math.h>
#include <time.h>
#include <stdint.h>

static const char* LOGPATHS[] = {
    "/storage/emulated/0/Android_unprotected/data/com.rockstargames.gtasa/mods/CamBobLog.txt",
    "/storage/emulated/0/Android_unprotected/data/com.rockstargames.gtasa/files/CamBobLog.txt"
};

static void Log(const char* fmt, ...) {
    char buf[512];
    va_list a; va_start(a, fmt);
    vsnprintf(buf, sizeof(buf), fmt, a);
    va_end(a);
    __android_log_print(ANDROID_LOG_INFO, "CamBob", "%s", buf);
    for (int i = 0; i < 2; i++) {
        FILE* f = fopen(LOGPATHS[i], "a");
        if (f) { fprintf(f, "%s\n", buf); fclose(f); }
    }
}

MYMOD(net.user.cambob, CamBob, 1.0, User)

// ---- AJUSTES (fuerza del temblor) ----
static const float WALK_SHAKE = 0.05f;
static const float RUN_SHAKE  = 0.12f;
static const float WALK_SPEED = 1.0f, RUN_SPEED = 4.5f;

static const int OFF_MATRIX_PTR = 0x14;
static const int OFF_MAT_POS    = 0x30;

struct CVec { float x, y, z; };

static void* hGTASA = nullptr;
static void* pTheCamera = nullptr;
static void* (*FindPlayerPed)(int) = nullptr;
static void (*CamShake)(void*, float, float, float, float) = nullptr;

static float g_speed = 0.f;
static CVec  g_lastPos = {0,0,0};
static double g_lastT = 0.0;
static bool  g_hasLast = false;
static int   g_frames = 0;

static double Now() { timespec t; clock_gettime(CLOCK_MONOTONIC, &t); return t.tv_sec + t.tv_nsec * 1e-9; }

static CVec* MatPos(void* p) {
    if (!p) return nullptr;
    uintptr_t m = *(uintptr_t*)((uintptr_t)p + OFF_MATRIX_PTR);
    return m ? (CVec*)(m + OFF_MAT_POS) : nullptr;
}

static void (*CCamera_Process_orig)(void*) = nullptr;
static void CCamera_Process_hook(void* self)
{
    CCamera_Process_orig(self);

    double t = Now();
    float dt = g_hasLast ? (float)(t - g_lastT) : 0.016f;
    if (dt <= 0.
