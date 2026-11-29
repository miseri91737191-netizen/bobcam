// CamBob v5b
#include <mod/amlmod.h>
#include <stdio.h>
#include <stdarg.h>
#include <math.h>
#include <time.h>
#include <stdint.h>

#define LOGF "/storage/emulated/0/Android_unprotected/data/com.rockstargames.gtasa/mods/CamBobLog.txt"
static void Log(const char* fmt, ...) {
    FILE* f = fopen(LOGF, "a");
    if (!f) return;
    va_list a; va_start(a, fmt); vfprintf(f, fmt, a); va_end(a);
    fputc('\n', f); fclose(f);
}

MYMOD(net.user.cambob, CamBob, 1.0, User)

static const float WALK_SHAKE = 0.05f, RUN_SHAKE = 0.12f;
static const float WALK_SPEED = 1.0f, RUN_SPEED = 4.5f;

struct CVec { float x, y, z; };
static void* pCam = nullptr;
static void* (*FindPlayerPed)(int) = nullptr;
static void (*CamShake)(void*, float, float, float, float) = nullptr;
static void (*Proc_orig)(void*) = nullptr;
static float g_speed = 0.f;
static CVec g_last = {0,0,0};
static double g_t = 0.0;
static bool g_has = false;
static int g_n = 0;

static double Now() { timespec t; clock_gettime(CLOCK_MONOTONIC, &t); return t.tv_sec + t.tv_nsec * 1e-9; }

static CVec* Pos(void* p) {
    if (!p) return nullptr;
    uintptr_t m = *(uintptr_t*)((uintptr_t)p + 0x14);
    return m ? (CVec*)(m + 0x30) : nullptr;
}

static void Proc_hook(void* self) {
    Proc_orig(self);
    double t = Now();
    float dt = g_has ? (float)(t - g_t) : 0.016f;
    if (dt <= 0.f || dt > 0.25f) dt = 0.016f;
    g_t = t;
    void* ped = FindPlayerPed ? FindPlayerPed(0) : nullptr;
    CVec* pp = Pos(ped);
    if (pp) {
        if (g_has) {
            float dx = pp->x - g_last.x, dy = pp->y - g_last.y;
            float v = sqrtf(dx*dx + dy*dy) / dt;
            if (v < 30.f) g_speed += (v - g_speed) * fminf(1.f, dt * 10.f);
        }
        g_last = *pp;
        g_has = true;
    }
    float s = 0.f;
    if (g_speed > RUN_SPEED) s = RUN_SHAKE;
    else if (g_speed > WALK_SPEED) s = WALK_SHAKE;
    if (CamShake && pCam && pp && s > 0.f) CamShake(pCam, s, pp->x, pp->y, pp->z);
    g_n++;
    if (g_n == 300) Log("frame 300: speed=%.2f s=%.2f", g_speed, s);
}

extern "C" void OnModLoad() {
    Log("OnModLoad v5b");
    void* h = (void*)aml->GetLibHandle("libGTASA.so");
    pCam = (void*)aml->GetSym(h, "TheCamera");
    FindPlayerPed = (void*(*)(int))aml->GetSym(h, "_Z13FindPlayerPedi");
    CamShake = (void(*)(void*, float, float, float, float))aml->GetSym(h, "_ZN7CCamera8CamShakeEffff");
    void* sProc = (void*)aml->GetSym(h, "_ZN7CCamera7ProcessEv");
    Log("cam=%p ped=%p shake=%p proc=%p", pCam, (void*)FindPlayerPed, (void*)CamShake, sProc);
    if (!pCam || !sProc) { Log("FALTAN SIMBOLOS"); return; }
    if (!CamShake) Log("NO ENCONTRE CamShake");
    aml->Hook(sProc, (void*)Proc_hook, (void**)&Proc_orig);
    Log("Hooks puestos");
}
