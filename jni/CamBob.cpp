// CamBob v6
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

// ---- AJUSTES ----
static const float WALK_SHAKE = 0.002f, RUN_SHAKE = 0.005f;
static const float FIRE_KICK = 0.040f;
static const double FIRE_INTERVAL = 0.12;
static const float WALK_SPEED = 1.0f, RUN_SPEED = 4.5f;

struct CVec { float x, y, z; };
static void* pCam = nullptr;
static void* (*FindPlayerPed)(int) = nullptr;
static void (*CamShake)(void*, float, float, float, float) = nullptr;
static void* (*GetPad)(int) = nullptr;
static bool (*PadWeapon)(void*, void*, bool) = nullptr;
static void (*Proc_orig)(void*) = nullptr;
static float g_speed = 0.f;
static CVec g_last = {0,0,0};
static double g_t = 0.0, g_kick = 0.0;
static bool g_has = false, g_loggedFire = false;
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
    if (CamShake && pCam && pp) {
        float s = 0.f;
        if (g_speed > RUN_SPEED) s = RUN_SHAKE;
        else if (g_speed > WALK_SPEED) s = WALK_SHAKE;
        bool firing = false;
        if (GetPad && PadWeapon && ped) firing = PadWeapon(GetPad(0), ped, false);
        if (firing && t - g_kick > FIRE_INTERVAL) {
            g_kick = t;
            s = FIRE_KICK;
            if (!g_loggedFire) { g_loggedFire = true; Log("disparo detectado"); }
        }
        if (s > 0.f) CamShake(pCam, s, pp->x, pp->y, pp->z);
    }
    g_n++;
    if (g_n == 300) Log("frame 300: speed=%.2f", g_speed);
}

extern "C" void OnModLoad() {
    Log("OnModLoad v6");
    void* h = (void*)aml->GetLibHandle("libGTASA.so");
    pCam = (void*)aml->GetSym(h, "TheCamera");
    FindPlayerPed = (void*(*)(int))aml->GetSym(h, "_Z13FindPlayerPedi");
    CamShake = (void(*)(void*, float, float, float, float))aml->GetSym(h, "_ZN7CCamera8CamShakeEffff");
    GetPad = (void*(*)(int))aml->GetSym(h, "_ZN4CPad6GetPadEi");
    PadWeapon = (bool(*)(void*, void*, bool))aml->GetSym(h, "_ZN4CPad9GetWeaponEP4CPedb");
    void* sProc = (void*)aml->GetSym(h, "_ZN7CCamera7ProcessEv");
    Log("cam=%p ped=%p shake=%p proc=%p pad=%p padweapon=%p", pCam, (void*)FindPlayerPed, (void*)CamShake, sProc, (void*)GetPad, (void*)PadWeapon);
    if (!pCam || !sProc) { Log("FALTAN SIMBOLOS"); return; }
    aml->Hook(sProc, (void*)Proc_hook, (void**)&Proc_orig);
    Log("Hooks puestos");
}
