// Проєкт 2. ЯВНЕ зв'язування з InterpolationDLL (SDK партнера).
// НЕ використовуємо InterpolationCAPI.h і InterpolationDLL.lib.
// DLL завантажується вручну через LoadLibrary(), адреси функцій - через GetProcAddress().

#include <windows.h>
#include <cstdio>
#include <cstddef>
#include <cstring>
#include "../common/EdgeCaseTests.h"

// Власні типи вказівників на функції (сигнатури з документації SDK)
typedef double (*InterpLagrangeFn)(const double* xs, const double* ys, size_t n, double x);
typedef double (*InterpLinearFn)(const double* xs, const double* ys, size_t n, double x);
typedef int    (*InterpBatchFn)(const double* xs, const double* ys, size_t n,
                                const double* query_xs, size_t m,
                                double* out_ys, size_t out_cap, size_t* out_count, int mode);
typedef double (*InterpErrorFn)(double exact_y, double approx_y);

int main(int argc, char* argv[])
{
    SetConsoleOutputCP(CP_UTF8);
    const bool onlyDemo = argc > 1 && std::strcmp(argv[1], "--demo") == 0;
    const bool onlyEdge = argc > 1 && std::strcmp(argv[1], "--edge") == 0;
    if (onlyEdge && argc > 2) edge::Filter() = argv[2];

    std::printf("=== Проєкт 2: явне зв'язування (LoadLibrary + GetProcAddress) - InterpolationSDK ===\n\n");

    // 1. Завантажуємо DLL під час виконання
    HMODULE hDll = LoadLibraryW(L"InterpolationDLL.dll");
    if (!hDll)
    {
        std::printf("Помилка LoadLibrary, код %lu. Чи лежить InterpolationDLL.dll поруч з .exe?\n",
                    GetLastError());
        return 1;
    }
    std::printf("LoadLibrary: InterpolationDLL.dll завантажено (HMODULE = %p)\n", (void*)hDll);

    // 2. Отримуємо адреси функцій за іменами (функції експортовані як extern "C")
    auto interp_lagrange = reinterpret_cast<InterpLagrangeFn>(GetProcAddress(hDll, "interp_lagrange"));
    auto interp_linear   = reinterpret_cast<InterpLinearFn>  (GetProcAddress(hDll, "interp_linear"));
    auto interp_batch    = reinterpret_cast<InterpBatchFn>   (GetProcAddress(hDll, "interp_batch"));
    auto interp_error    = reinterpret_cast<InterpErrorFn>   (GetProcAddress(hDll, "interp_error"));

    if (!interp_lagrange || !interp_linear || !interp_batch || !interp_error)
    {
        std::printf("Помилка GetProcAddress: не знайдено одну з функцій (код %lu)\n", GetLastError());
        FreeLibrary(hDll);
        return 2;
    }
    std::printf("GetProcAddress: усі 4 функції знайдено\n");
    std::printf("  interp_lagrange -> %p\n", (void*)interp_lagrange);
    std::printf("  interp_linear   -> %p\n", (void*)interp_linear);
    std::printf("  interp_batch    -> %p\n", (void*)interp_batch);
    std::printf("  interp_error    -> %p\n", (void*)interp_error);

    // 3. Викликаємо через вказівники - ті самі тести, що й у Проєкті 1
    if (!onlyEdge)
    {
        const double xs[] = { 0.0, 1.0, 2.0, 3.0, 4.0 };
        const double ys[] = { 0.0, 1.0, 8.0, 27.0, 64.0 };
        const size_t n = sizeof(xs) / sizeof(xs[0]);

        std::printf("\nВузли f(x) = x^3: x = {0, 1, 2, 3, 4}, y = {0, 1, 8, 27, 64}\n\n");
        std::printf("  x     точне      Лагранж     похибка     лінійна     похибка\n");
        for (double x : { 0.5, 1.5, 2.5, 3.5 })
        {
            const double exact = x * x * x;
            const double yl = interp_lagrange(xs, ys, n, x);
            const double yn = interp_linear(xs, ys, n, x);
            std::printf("  %.1f  %9.4f  %10.4f  %10.2e  %10.4f  %10.2e\n",
                        x, exact, yl, interp_error(exact, yl), yn, interp_error(exact, yn));
        }

        const double q[] = { 0.25, 1.75, 3.25 };
        double out[3] = {};
        size_t count = 0;
        int rc = interp_batch(xs, ys, n, q, 3, out, 3, &count, 1);
        std::printf("\ninterp_batch (Лагранж): код = %d, count = %zu -> [%.6f, %.6f, %.6f]\n",
                    rc, count, out[0], out[1], out[2]);
        rc = interp_batch(xs, ys, n, q, 3, out, 3, &count, 0);
        std::printf("interp_batch (лінійна): код = %d, count = %zu -> [%.6f, %.6f, %.6f]\n",
                    rc, count, out[0], out[1], out[2]);

        rc = interp_batch(nullptr, ys, n, q, 3, out, 3, &count, 1);
        std::printf("\nНекоректні аргументи (xs = nullptr) -> код = %d (очікується помилка)\n", rc);
    }

    if (!onlyDemo)
    {
        const InterpApi api{ interp_lagrange, interp_linear, interp_batch, interp_error };
        const edge::Stats st = edge::RunAll(api);
        if (st.hang > 0)
        {
            // Потік, зупинений TerminateThread, міг залишити DLL у невизначеному стані,
            // тому FreeLibrary не викликаємо - ОС звільнить модуль при завершенні процесу.
            std::printf("\nFreeLibrary пропущено: був завислий виклик усередині DLL.\n");
            std::fflush(stdout);
            ExitProcess(0);
        }
    }

    // 4. Вивантажуємо DLL
    FreeLibrary(hDll);
    std::printf("\nFreeLibrary: DLL вивантажено. Готово.\n");
    return 0;
}
