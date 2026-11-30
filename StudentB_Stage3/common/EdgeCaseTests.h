// EdgeCaseTests.h - спільний набір тестів граничних і некоректних даних
// для InterpolationDLL (SDK партнера). НЕ підключає InterpolationCAPI.h:
// працює через структуру вказівників на функції, тому використовується в обох проєктах:
//   Project1 (неявне) - заповнює InterpApi адресами імпортованих функцій;
//   Project2 (явне)   - заповнює InterpApi результатами GetProcAddress().
//
// Кожен тест виконується в окремому потоці під захистом SEH (__try/__except),
// тому навіть Access Violation усередині DLL не зупиняє програму, а фіксується.
// Якщо функція не повертає керування за kTimeoutMs - вердикт HANG.

#pragma once
#include <windows.h>
#include <cmath>
#include <cstdio>
#include <cstddef>
#include <cstring>
#include <limits>
#include <vector>

struct InterpApi
{
    double (*lagrange)(const double*, const double*, size_t, double);
    double (*linear)(const double*, const double*, size_t, double);
    int    (*batch)(const double*, const double*, size_t, const double*, size_t,
                    double*, size_t, size_t*, int);
    double (*error)(double, double);
};

namespace edge {

constexpr DWORD kTimeoutMs = 5000;
const double kNaN = std::numeric_limits<double>::quiet_NaN();
const double kInf = std::numeric_limits<double>::infinity();

struct Ctx
{
    const InterpApi* api;
    char  actual[160];
    bool  pass;
    void (*body)(Ctx&);
};

// --- SEH-обгортка: без об'єктів з деструкторами всередині (вимога __try) ---
inline int GuardedCall(Ctx* c, DWORD* code)
{
    __try { c->body(*c); return 0; }
    __except (EXCEPTION_EXECUTE_HANDLER) { *code = GetExceptionCode(); return 1; }
}

struct ThreadArgs { Ctx* c; DWORD code; int crashed; };

inline DWORD WINAPI ThreadProc(LPVOID p)
{
    ThreadArgs* a = static_cast<ThreadArgs*>(p);
    a->crashed = GuardedCall(a->c, &a->code);
    return 0;
}

struct Stats { int ok = 0, mismatch = 0, crash = 0, hang = 0; };

// Фільтр груп тестів (L, I, B, R); nullptr - усі групи
inline const char*& Filter() { static const char* f = nullptr; return f; }
inline bool Sel(char g) { return Filter() == nullptr || std::strchr(Filter(), g) != nullptr; }

inline void Run(const InterpApi& api, Stats& st, const char* id, const char* name,
                const char* expected, void (*body)(Ctx&))
{
    if (!Sel(id[0])) return;
    Ctx c{};
    c.api = &api; c.body = body; c.pass = false;
    std::snprintf(c.actual, sizeof(c.actual), "-");

    ThreadArgs a{ &c, 0, 0 };
    LARGE_INTEGER f, t0, t1;
    QueryPerformanceFrequency(&f);
    QueryPerformanceCounter(&t0);

    HANDLE h = CreateThread(nullptr, 0, ThreadProc, &a, 0, nullptr);
    DWORD w = WaitForSingleObject(h, kTimeoutMs);
    QueryPerformanceCounter(&t1);
    double ms = 1000.0 * double(t1.QuadPart - t0.QuadPart) / double(f.QuadPart);

    const char* verdict;
    char info[200];
    if (w == WAIT_TIMEOUT)
    {
        TerminateThread(h, 1);
        verdict = "HANG";
        std::snprintf(info, sizeof(info), "не повернула керування за %lu мс", kTimeoutMs);
        ++st.hang;
    }
    else if (a.crashed)
    {
        verdict = "CRASH";
        std::snprintf(info, sizeof(info), "виняток 0x%08lX%s", a.code,
                      a.code == 0xC0000005 ? " (Access Violation)" : "");
        ++st.crash;
    }
    else
    {
        verdict = c.pass ? "OK" : "MISMATCH";
        std::snprintf(info, sizeof(info), "%s", c.actual);
        c.pass ? ++st.ok : ++st.mismatch;
    }
    CloseHandle(h);

    std::printf("[%-3s] %-8s %s\n", id, verdict, name);
    std::printf("        очікування: %s\n", expected);
    std::printf("        фактично  : %s  (%.1f мс)\n", info, ms);
}

// ------------------------------- тестові дані -------------------------------
// Таблиця f(x) = x^2 на вузлах 0..3
static const double kX[] = { 0.0, 1.0, 2.0, 3.0 };
static const double kY[] = { 0.0, 1.0, 4.0, 9.0 };

#define LAG(c, ...) (c).api->lagrange(__VA_ARGS__)
#define LIN(c, ...) (c).api->linear(__VA_ARGS__)
#define BAT(c, ...) (c).api->batch(__VA_ARGS__)
#define ERR(c, ...) (c).api->error(__VA_ARGS__)

inline void SetD(Ctx& c, double v, bool pass)
{ std::snprintf(c.actual, sizeof(c.actual), "%.10g", v); c.pass = pass; }

inline void SetB(Ctx& c, int rc, size_t cnt, const double* r, bool pass)
{
    int k = std::snprintf(c.actual, sizeof(c.actual), "код %d, count = %zu", rc, cnt);
    for (size_t i = 0; r && i < cnt && i < 4 && k < 120; ++i)
        k += std::snprintf(c.actual + k, sizeof(c.actual) - k, "%s%.6g", i ? ", " : " [", r[i]);
    if (r && cnt) std::snprintf(c.actual + k, sizeof(c.actual) - k, "]");
    c.pass = pass;
}

inline Stats RunAll(const InterpApi& api)
{
    Stats st;
    std::printf("\n========== ТЕСТИ ГРАНИЧНИХ ТА НЕКОРЕКТНИХ ДАНИХ ==========\n");
    std::printf("(кожен тест - в окремому потоці під SEH, таймаут %lu мс)\n", kTimeoutMs);

    // ---------------- interp_lagrange ----------------
    if (Sel('L')) std::printf("\n--- interp_lagrange ---\n");
    Run(api, st, "L1", "xs = nullptr", "NaN, без збою", [](Ctx& c) {
        double v = LAG(c, nullptr, kY, 4, 1.5); SetD(c, v, std::isnan(v)); });
    Run(api, st, "L2", "ys = nullptr", "NaN, без збою", [](Ctx& c) {
        double v = LAG(c, kX, nullptr, 4, 1.5); SetD(c, v, std::isnan(v)); });
    Run(api, st, "L3", "n = 0 (порожній масив)", "NaN", [](Ctx& c) {
        double v = LAG(c, kX, kY, 0, 1.5); SetD(c, v, std::isnan(v)); });
    Run(api, st, "L4", "x = NaN", "NaN", [](Ctx& c) {
        double v = LAG(c, kX, kY, 4, kNaN); SetD(c, v, std::isnan(v)); });
    Run(api, st, "L5", "x = +Inf", "NaN", [](Ctx& c) {
        double v = LAG(c, kX, kY, 4, kInf); SetD(c, v, std::isnan(v)); });
    Run(api, st, "L6", "ys містить NaN", "NaN", [](Ctx& c) {
        const double y[] = { 0.0, kNaN, 4.0, 9.0 };
        double v = LAG(c, kX, y, 4, 1.5); SetD(c, v, std::isnan(v)); });
    Run(api, st, "L7", "n = 1 (один вузол)", "ys[0] = 5", [](Ctx& c) {
        const double x[] = { 2.0 }, y[] = { 5.0 };
        double v = LAG(c, x, y, 1, 100.0); SetD(c, v, v == 5.0); });
    Run(api, st, "L8", "дублікат вузла xs = {0, 1, 1, 3}", "NaN (ділення на 0 відловлено)", [](Ctx& c) {
        const double x[] = { 0.0, 1.0, 1.0, 3.0 };
        double v = LAG(c, x, kY, 4, 1.5); SetD(c, v, std::isnan(v)); });
    Run(api, st, "L9", "контроль: x^2 у точці 1.5", "2.25", [](Ctx& c) {
        double v = LAG(c, kX, kY, 4, 1.5); SetD(c, v, std::fabs(v - 2.25) < 1e-12); });
    Run(api, st, "L10", "переповнення: xs = {0, 1e-200}, x = 1e200", "Inf/NaN, без збою", [](Ctx& c) {
        const double x[] = { 0.0, 1e-200 }, y[] = { 0.0, 1.0 };
        double v = LAG(c, x, y, 2, 1e200); SetD(c, v, !std::isfinite(v)); });
    Run(api, st, "L11", "5 000 рівновіддалених вузлів f(x) = x, x = 0.5", "~0.5", [](Ctx& c) {
        static std::vector<double> x(5000), y(5000);
        for (size_t i = 0; i < x.size(); ++i) { x[i] = double(i) / 4999.0; y[i] = x[i]; }
        double v = LAG(c, x.data(), y.data(), x.size(), 0.5); SetD(c, v, std::fabs(v - 0.5) < 1e-6); });
    Run(api, st, "L12", "надвеликий масив: 200 000 вузлів (O(n^2))", "результат або відмова за скінченний час", [](Ctx& c) {
        static std::vector<double> x(200000), y(200000);
        for (size_t i = 0; i < x.size(); ++i) { x[i] = double(i); y[i] = 1.0; }
        double v = LAG(c, x.data(), y.data(), x.size(), 0.5); SetD(c, v, true); });

    // ---------------- interp_linear ----------------
    if (Sel('I')) std::printf("\n--- interp_linear ---\n");
    Run(api, st, "I1", "xs = nullptr", "NaN, без збою", [](Ctx& c) {
        double v = LIN(c, nullptr, kY, 4, 1.5); SetD(c, v, std::isnan(v)); });
    Run(api, st, "I2", "n = 0", "NaN", [](Ctx& c) {
        double v = LIN(c, kX, kY, 0, 1.5); SetD(c, v, std::isnan(v)); });
    Run(api, st, "I3", "x = -Inf", "NaN", [](Ctx& c) {
        double v = LIN(c, kX, kY, 4, -kInf); SetD(c, v, std::isnan(v)); });
    Run(api, st, "I4", "n = 1 (один вузол)", "ys[0] = 5", [](Ctx& c) {
        const double x[] = { 2.0 }, y[] = { 5.0 };
        double v = LIN(c, x, y, 1, -7.0); SetD(c, v, v == 5.0); });
    Run(api, st, "I5", "контроль: x = 1.5 між вузлами 1 і 2", "2.5", [](Ctx& c) {
        double v = LIN(c, kX, kY, 4, 1.5); SetD(c, v, std::fabs(v - 2.5) < 1e-12); });
    Run(api, st, "I6", "x = 10 поза таблицею (екстраполяція)", "44 (продовження відрізка [2;3])", [](Ctx& c) {
        double v = LIN(c, kX, kY, 4, 10.0); SetD(c, v, std::fabs(v - 44.0) < 1e-12); });
    Run(api, st, "I7", "невпорядковані xs = {3, 2, 1, 0}, x = 1.5", "2.5 або помилка (NaN)", [](Ctx& c) {
        const double x[] = { 3.0, 2.0, 1.0, 0.0 }, y[] = { 9.0, 4.0, 1.0, 0.0 };
        double v = LIN(c, x, y, 4, 1.5); SetD(c, v, std::isnan(v) || std::fabs(v - 2.5) < 1e-12); });
    Run(api, st, "I8", "надвеликий масив: 5 000 000 вузлів f(x) = x, x = 0.5", "0.5", [](Ctx& c) {
        static std::vector<double> x(5'000'000), y(5'000'000);
        for (size_t i = 0; i < x.size(); ++i) { x[i] = double(i) / double(x.size() - 1); y[i] = x[i]; }
        double v = LIN(c, x.data(), y.data(), x.size(), 0.5); SetD(c, v, std::fabs(v - 0.5) < 1e-9); });
    Run(api, st, "I9", "n більше реального розміру (4 ел., n = 10^12) - порушення контракту клієнтом",
        "не перевіряється бібліотекою (UB)", [](Ctx& c) {
        double* x = new double[4]{ 0, 1, 2, 3 }; double* y = new double[4]{ 0, 1, 4, 9 };
        double v = LIN(c, x, y, 1'000'000'000'000ull, 1.5); delete[] x; delete[] y;
        std::snprintf(c.actual, sizeof(c.actual), "%.10g (випадково без збою)", v); c.pass = true; });

    // ---------------- interp_batch ----------------
    if (Sel('B')) std::printf("\n--- interp_batch ---\n");
    Run(api, st, "B1", "xs = nullptr", "-1, count = 0", [](Ctx& c) {
        const double q[] = { 0.5 }; double o[1]; size_t n = 99;
        int rc = BAT(c, nullptr, kY, 4, q, 1, o, 1, &n, 0); SetB(c, rc, n, nullptr, rc == -1 && n == 0); });
    Run(api, st, "B2", "query_xs = nullptr", "-1", [](Ctx& c) {
        double o[1]; size_t n = 99;
        int rc = BAT(c, kX, kY, 4, nullptr, 1, o, 1, &n, 0); SetB(c, rc, n, nullptr, rc == -1 && n == 0); });
    Run(api, st, "B3", "out_ys = nullptr", "-1", [](Ctx& c) {
        const double q[] = { 0.5 }; size_t n = 99;
        int rc = BAT(c, kX, kY, 4, q, 1, nullptr, 1, &n, 0); SetB(c, rc, n, nullptr, rc == -1 && n == 0); });
    Run(api, st, "B4", "out_count = nullptr", "-1, без збою", [](Ctx& c) {
        const double q[] = { 0.5 }; double o[1];
        int rc = BAT(c, kX, kY, 4, q, 1, o, 1, nullptr, 0); SetB(c, rc, 0, nullptr, rc == -1); });
    Run(api, st, "B5", "m = 0 (порожній запит)", "0 або -1, count = 0", [](Ctx& c) {
        const double q[] = { 0.5 }; double o[1]; size_t n = 99;
        int rc = BAT(c, kX, kY, 4, q, 0, o, 1, &n, 0); SetB(c, rc, n, nullptr, (rc == 0 || rc == -1) && n == 0); });
    Run(api, st, "B6", "out_cap = 2 < m = 3", "-2, без виходу за буфер", [](Ctx& c) {
        const double q[] = { 0.5, 1.5, 2.5 }; double o[3] = { 0, 0, -777 }; size_t n = 99;
        int rc = BAT(c, kX, kY, 4, q, 3, o, 2, &n, 0); SetB(c, rc, n, nullptr, rc == -2 && n == 0 && o[2] == -777); });
    Run(api, st, "B7", "mode = 2 (невідомий режим)", "-1", [](Ctx& c) {
        const double q[] = { 0.5 }; double o[1]; size_t n = 99;
        int rc = BAT(c, kX, kY, 4, q, 1, o, 1, &n, 2); SetB(c, rc, n, nullptr, rc == -1); });
    Run(api, st, "B8", "mode = -1", "-1", [](Ctx& c) {
        const double q[] = { 0.5 }; double o[1]; size_t n = 99;
        int rc = BAT(c, kX, kY, 4, q, 1, o, 1, &n, -1); SetB(c, rc, n, nullptr, rc == -1); });
    Run(api, st, "B9", "Лагранж з дублікатом вузла", "-1", [](Ctx& c) {
        const double x[] = { 0.0, 1.0, 1.0, 3.0 }, q[] = { 0.5 }; double o[1]; size_t n = 99;
        int rc = BAT(c, x, kY, 4, q, 1, o, 1, &n, 1); SetB(c, rc, n, nullptr, rc == -1); });
    Run(api, st, "B10", "query_xs[2] = NaN (решта коректні)", "-1, count = 0, буфер не змінено", [](Ctx& c) {
        const double q[] = { 0.5, 1.5, kNaN }; double o[3] = { -777, -777, -777 }; size_t n = 99;
        int rc = BAT(c, kX, kY, 4, q, 3, o, 3, &n, 0);
        std::snprintf(c.actual, sizeof(c.actual), "код %d, count = %zu, out_ys = [%g, %g, %g]", rc, n, o[0], o[1], o[2]);
        c.pass = rc == -1 && n == 0 && o[0] == -777; });
    Run(api, st, "B11", "переповнення у Лагранжі (результат Inf)", "-1", [](Ctx& c) {
        const double x[] = { 0.0, 1e-200 }, y[] = { 0.0, 1.0 }, q[] = { 1e200 }; double o[1]; size_t n = 99;
        int rc = BAT(c, x, y, 2, q, 1, o, 1, &n, 1); SetB(c, rc, n, nullptr, rc == -1); });
    Run(api, st, "B12", "контроль: Лагранж у {0.5, 1.5, 2.5}", "0, [0.25, 2.25, 6.25]", [](Ctx& c) {
        const double q[] = { 0.5, 1.5, 2.5 }; double o[3]; size_t n = 0;
        int rc = BAT(c, kX, kY, 4, q, 3, o, 3, &n, 1);
        SetB(c, rc, n, o, rc == 0 && n == 3 && std::fabs(o[1] - 2.25) < 1e-12); });
    Run(api, st, "B13", "великий запит: m = 1 000 000 точок (лінійна)", "0, count = 1000000", [](Ctx& c) {
        static std::vector<double> q(1'000'000), o(1'000'000);
        for (size_t i = 0; i < q.size(); ++i) q[i] = 3.0 * double(i) / double(q.size());
        size_t n = 0; int rc = BAT(c, kX, kY, 4, q.data(), q.size(), o.data(), o.size(), &n, 0);
        SetB(c, rc, n, nullptr, rc == 0 && n == q.size()); });

    // ---------------- interp_error ----------------
    if (Sel('R')) std::printf("\n--- interp_error ---\n");
    Run(api, st, "R1", "exact = NaN", "NaN", [](Ctx& c) {
        double v = ERR(c, kNaN, 1.0); SetD(c, v, std::isnan(v)); });
    Run(api, st, "R2", "approx = +Inf", "NaN", [](Ctx& c) {
        double v = ERR(c, 1.0, kInf); SetD(c, v, std::isnan(v)); });
    Run(api, st, "R3", "контроль: |2.25 - 2.5|", "0.25", [](Ctx& c) {
        double v = ERR(c, 2.25, 2.5); SetD(c, v, std::fabs(v - 0.25) < 1e-15); });
    Run(api, st, "R4", "переповнення: |1e308 - (-1e308)|", "+Inf, без збою", [](Ctx& c) {
        double v = ERR(c, 1e308, -1e308); SetD(c, v, std::isinf(v)); });

    std::printf("\n========== ПІДСУМОК ==========\n");
    std::printf("OK: %d | MISMATCH: %d | CRASH (перехоплено SEH): %d | HANG: %d | усього: %d\n",
                st.ok, st.mismatch, st.crash, st.hang, st.ok + st.mismatch + st.crash + st.hang);
    return st;
}

#undef LAG
#undef LIN
#undef BAT
#undef ERR

} // namespace edge
