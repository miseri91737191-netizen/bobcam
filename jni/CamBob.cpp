// CamBob - balanceo de camara (caminar / correr / disparar) para GTA SA Android 2.00 (armeabi-v7a)
// Requiere AML (Android Mod Loader) y su header <mod/amlmod.h>.
// SIN PROBAR. Los simbolos y offsets marcados [VERIFICAR] hay que comprobarlos.
#include <mod/amlmod.h>
#include <android/log.h>
#include <math.h>
#include <time.h>
#include <stdint.h>

#define LOGI(...) __android_log_print(ANDROID_LOG_INFO, "CamBob", __VA_ARGS__)
#define LOGE(...) __android_log_print(ANDROID_LOG_ERROR, "CamBob", __VA_ARGS__)

MYMOD(net.user.cambob, CamBob, 1.0, User)

// ---------------- AJUSTES ----------------
static const float WALK_AMP_Z = 0.010f, WALK_AMP_X = 0.008f, WALK_FREQ = 7.0f;
static const float RUN_AMP_Z  = 0.030f, RUN_AMP_X  = 0.020f, RUN_FREQ  = 11.0f;
static const float KICK_AMP_Z = 0.060f, KICK_DECAY = 8.0f;
static const float WALK_SPEED = 1.0f,   RUN_SPEED  = 4.5f;

// ---------------- OFFSETS [VERIFICAR] ----------------
static const int OFF_MATRIX_PTR = 0x14;
static const int OFF_MAT_RIGHT  = 0x00;
static const int OFF_MAT_POS    = 0x30;

struct CVec { float x, y, z; };

static void* hGTASA = nullptr;
static uintptr_t pGTASA = 0;
static void* pTheCamera = nullptr;
static void* (*FindPlayerPed)(int) = nullptr;

static float g_phase = 0.f, g_kick = 0.f, g_speed = 0.f;
static CVec  g_lastPos = {0,0,0};
static double g_lastT = 0.0;
static bool  g_hasLast = false;

static double Now() { timespec t; clock_gettime(CLOCK_MONOTONIC, &t); return t.tv_sec + t.tv_nsec * 1e-9; }

static CVec* MatPos(void* placeable) {
    uintptr_t m = *(uintptr_t*)((uintptr_t)placeable + OFF_MATRIX_PTR);
    return m ? (CVec*)(m + OFF_MAT_POS) : nullptr;
}
static CVec* MatRight(void* placeable) {
    uintptr_t m = *(uintptr_t*)((uintptr_t)placeable + OFF_MATRIX_PTR);
    return m ? (CVec*)(m + OFF_MAT_RIGHT) : nullptr;
}

static void (*CCamera_Process_orig)(void*) = nullptr;
static void CCamera_Process_hook(void* self)
{
    CCamera_Process_orig(self);

    double t = Now();
    float dt = g_hasLast ? (float)(t - g_lastT) : 0.016f;
    if (dt <= 0.f || dt > 0.25f) dt = 0.016f;
    g_lastT = t;

    void* ped = FindPlayerPed ? FindPlayerPed(0) : nullptr;
    CVec* pp = ped ? MatPos(ped) : nullptr;
    if (pp) {
        if (g_hasLast) {
            float dx = pp->x - g_lastPos.x, dy = pp->y - g_lastPos.y;
            float v = sqrtf(dx*dx + dy*dy) / dt;
            if (v < 30.f) g_speed += (v - g_speed) * fminf(1.f, dt * 10.f);
        }
        g_lastPos = *pp;
        g_hasLast = true;
    }

    float amZ = 0, amX = 0, freq = WALK_FREQ;
    if (g_speed > RUN_SPEED)       { amZ = RUN_AMP_Z;  amX = RUN_AMP_X;  freq = RUN_FREQ; }
    else if (g_speed > WALK_SPEED) { amZ = WALK_AMP_Z; amX = WALK_AMP_X; freq = WALK_FREQ; }

    g_phase += dt * freq;
    float bobZ = sinf(g_phase * 2.f) * amZ - g_kick;
    float bobX = sinf(g_phase) * amX;
    g_kick -= g_kick * fminf(1.f, KICK_DECAY * dt);

    CVec* cp = MatPos(pTheCamera);
    CVec* cr = MatRight(pTheCamera);
    if (cp && cr) {
        cp->x += cr->x * bobX;
        cp->y += cr->y * bobX;
        cp->z += bobZ;
    }
}

static bool (*CWeapon_Fire_orig)(void*, void*, void*, void*, void*, void*, void*) = nullptr;
static bool CWeapon_Fire_hook(void* self, void* shooter, void* a, void* b, void* c, void* d, void* e)
{
    bool r = CWeapon_Fire_orig(self, shooter, a, b, c, d, e);
    if (r && FindPlayerPed && shooter == FindPlayerPed(0)) g_kick = KICK_AMP_Z;
    return r;
}

extern "C" void OnModLoad()
{
    pGTASA = aml->GetLib("libGTASA.so");
    hGTASA = aml->GetLibHandle("libGTASA.so");

    pTheCamera    = (void*)aml->GetSym(hGTASA, "TheCamera");
    FindPlayerPed = (void*(*)(int))aml->GetSym(hGTASA, "_Z13FindPlayerPedi");
    void* sProc   = (void*)aml->GetSym(hGTASA, "_ZN7CCamera7ProcessEv");
    void* sFire   = (void*)aml->GetSym(hGTASA, "_ZN7CWeapon4FireEP4CPedP7CVectorS3_P7CEntityS3_S3_");

    LOGI("TheCamera=%p FindPlayerPed=%p Process=%p Fire=%p", pTheCamera, (void*)FindPlayerPed, sProc, sFire);

    if (!pTheCamera || !sProc) { LOGE("Faltan simbolos de camara: revisa con nm -D libGTASA.so"); return; }
    aml->Hook(sProc, (void*)CCamera_Process_hook, (void**)&CCamera_Process_orig);
    if (sFire) aml->Hook(sFire, (void*)CWeapon_Fire_hook, (void**)&CWeapon_Fire_orig);
}
