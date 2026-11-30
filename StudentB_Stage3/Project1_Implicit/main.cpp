// Проєкт 1. НЕЯВНЕ зв'язування з InterpolationDLL (SDK партнера).
// Підключаємо заголовок SDK, лінкуємо InterpolationDLL.lib (див. CMakeLists.txt)
// і викликаємо функції напряму - DLL завантажує Windows під час старту програми.

#include <windows.h>
#include <cstdio>
#include <cstring>
#include "InterpolationCAPI.h"
#include "../common/EdgeCaseTests.h"

int main(int argc, char* argv[])
{
    SetConsoleOutputCP(CP_UTF8);
    // Режими: без аргументів - усе; --demo - лише демонстрація; --edge [групи] - граничні випадки
    const bool onlyDemo = argc > 1 && std::strcmp(argv[1], "--demo") == 0;
    const bool onlyEdge = argc > 1 && std::strcmp(argv[1], "--edge") == 0;
    if (onlyEdge && argc > 2) edge::Filter() = argv[2];

    std::printf("=== Проєкт 1: неявне зв'язування (.h + .lib) - InterpolationSDK ===\n");

    if (!onlyEdge)
    {
        // Таблиця функції f(x) = x^3 на вузлах 0, 1, 2, 3, 4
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
        // Ті самі імпортовані функції, передані в спільний набір тестів
        const InterpApi api{ interp_lagrange, interp_linear, interp_batch, interp_error };
        edge::RunAll(api);
    }

    std::printf("\nГотово.\n");
    std::fflush(stdout);
    ExitProcess(0);   // завершення без очікування примусово зупинених тест-потоків
}
