// CamBob v4 - diagnostico en varias rutas
#include <mod/amlmod.h>
#include <android/log.h>
#include <stdio.h>
#include <stdarg.h>
#include <math.h>
#include <time.h>
#include <stdint.h>

static const char* LOGPATHS[] = {
    "/storage/emulated/0/Android_unprotected/data/com.rockstargames.gtasa/mods/CamBobLog.txt",
    "/storage/emulated/0/Android_unprotected/data/com.rockstargames.gtasa/files/CamBobLog.txt",
    "/storage/emulated/0/Android/data/com.rockstargames.gtasa/files/CamBobLog.txt",
    "/storage/emulated/0/CamBobLog.txt"
};

static void Log(const char* fmt, ...) {
    char buf[512];
    va_list a; va_start(a, fmt);
    vsnprintf(buf, sizeof(buf), fmt, a);
    va_end(a);
    __android_log_print(ANDROID_LOG_INFO, "CamBob", "%s", buf);
    for (int i = 0; i < 4; i++) {
        FILE* f = fopen(LOGPATHS[i], "a");
        if (f) { fprintf(f, "%s\n", buf); fclose(f); }
    }
}

// Se ejecuta apenas el juego carga el .so, antes que AML llame a OnModLoad
__attribute__((constructor)) static void OnSoLoaded() {
    Log("CamBob: .so cargado (constructor)");
}

MYMOD(net.user.cambob, CamBob, 1.0, User)

static const float WALK_AMP_Z = 0.05f, WALK_AMP_X = 0.04f, WALK_FREQ = 7.0f;
static const float RUN_AMP_Z  = 0.15f, RUN_AMP_X  = 0.10f, RUN_FREQ  = 11.0f;
static const float KICK_AMP_Z = 0.30f, KICK_DECAY = 8.0f;
static const float WALK_SPEED = 1.0f,  RUN_SPEED  = 4.5f;

static const int OFF_MATRIX_PTR = 0x14;
static const int OFF_MAT_RIGHT  = 0x00;
static const int OFF_MAT_POS    = 0x30;

struct CVec { float x, y, z; };

static void* hGTASA = nullptr;
static void* pTheCamera = nullptr;
static void* (*FindPlayerPed)(int) = nullptr;

static float g_phase = 0.f, g_kick = 0.f, g_speed = 0.f;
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
static CVec* MatRight(void* p) {
    if (!p) return nullptr;
    uintptr_t m = *(uintptr_t*)((uintptr_t)p + OFF_MATRIX_PTR);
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
    CVec* pp = MatPos(ped);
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

    g_frames++;
    if (g_frames == 300 || g_frames == 1800)
        Log("frame %d: ped=%p pedpos=%p camMat=%p speed=%.2f", g_frames, ped, (void*)pp, (void*)cp, g_speed);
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
    Log("OnModLoad llamado por AML");
    hGTASA = (void*)aml->GetLibHandle("libGTASA.so");
    Log("hGTASA=%p", hGTASA);

    pTheCamera    = (void*)aml->GetSym(hGTASA, "TheCamera");
    FindPlayerPed = (void*(*)(int))aml->GetSym(hGTASA, "_Z13FindPlayerPedi");
    void* sProc   = (void*)aml->GetSym(hGTASA, "_ZN7CCamera7ProcessEv");
    void* sFire   = (void*)aml->GetSym(hGTASA, "_ZN7CWeapon4FireEP4CPedP7CVectorS3_P7CEntityS3_S3_");

    Log("TheCamera=%p FindPlayerPed=%p Process=%p Fire=%p", pTheCamera, (void*)FindPlayerPed, sProc, sFire);

    if (!pTheCamera || !sProc) { Log("FALTAN SIMBOLOS DE CAMARA - el mod no hace nada"); return; }
    aml->Hook(sProc, (void*)CCamera_Process_hook, (void**)&CCamera_Process_orig);
    if (sFire) aml->Hook(sFire, (void*)CWeapon_Fire_hook, (void**)&CWeapon_Fire_orig);
    Log("Hooks puestos");
}
