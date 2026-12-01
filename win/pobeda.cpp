#include <iostream>
#include <cmath>
#include <windows.h>

using namespace std;

/* Вариант: 8 (BFJK)
* B – потоки одного процесса (CreateThread);
* D – критические секции (CRITICAL_SECTION);
* J – файлы, отображаемые в память;
* L – гипотенуза по двум катетам; c = sqrt(a^2 + b^2)
*/

// Состояния конечного автомата для синхронизации потоков
enum TaskState {
    STATE_IDLE = 0,  // Ожидание новой задачи
    STATE_MULT = 1,  // Выполнить умножение (arg1 * arg2)
    STATE_ADD  = 2,  // Выполнить сложение (arg1 + arg2)
    STATE_SQRT = 3,  // Выполнить корень sqrt(arg1)
    STATE_DONE = 4,  // Вычисление завершено, результат в result
    STATE_EXIT = -1  // Команда завершения всех потоков
};

// Структура, размещаемая в файле, отображаемом в память
struct Data {
    double arg1;
    double arg2;
    double result;
    int state;
};

CRITICAL_SECTION cs;

// Служебный поток 1: Умножение
DWORD WINAPI ThreadMult(LPVOID lpParam) {
    HANDLE hMapFile = (HANDLE)lpParam;
    Data* data = (Data*)MapViewOfFile(hMapFile, FILE_MAP_ALL_ACCESS, 0, 0, sizeof(Data));
    if (data == NULL) {
        cout << "[ThreadMult] Ошибка MapViewOfFile: " << GetLastError() << endl;
        return 1;
    }

    EnterCriticalSection(&cs);
    cout << "[ThreadMult] Поток запущен (ID: " << GetCurrentThreadId() << ")" << endl;
    LeaveCriticalSection(&cs);

    while (true) {
        EnterCriticalSection(&cs);
        if (data->state == STATE_EXIT) {
            cout << "[ThreadMult] Завершение работы." << endl;
            LeaveCriticalSection(&cs);
            break;
        }
        if (data->state == STATE_MULT) {
            data->result = data->arg1 * data->arg2;
            cout << "[ThreadMult] Вычисляю: " << data->arg1 << " * " << data->arg2
                 << " = " << data->result << endl;
            data->state = STATE_DONE;
            LeaveCriticalSection(&cs);
        } else {
            LeaveCriticalSection(&cs);
            Sleep(1); // Уступаем процессорное время, чтобы не нагружать CPU на 100%
        }
    }

    UnmapViewOfFile(data);
    return 0;
}

// Служебный поток 2: Сложение
DWORD WINAPI ThreadAdd(LPVOID lpParam) {
    HANDLE hMapFile = (HANDLE)lpParam;
    Data* data = (Data*)MapViewOfFile(hMapFile, FILE_MAP_ALL_ACCESS, 0, 0, sizeof(Data));
    if (data == NULL) {
        cout << "[ThreadAdd] Ошибка MapViewOfFile: " << GetLastError() << endl;
        return 1;
    }

    EnterCriticalSection(&cs);
    cout << "[ThreadAdd] Поток запущен (ID: " << GetCurrentThreadId() << ")" << endl;
    LeaveCriticalSection(&cs);

    while (true) {
        EnterCriticalSection(&cs);
        if (data->state == STATE_EXIT) {
            cout << "[ThreadAdd] Завершение работы." << endl;
            LeaveCriticalSection(&cs);
            break;
        }
        if (data->state == STATE_ADD) {
            data->result = data->arg1 + data->arg2;
            cout << "[ThreadAdd] Вычисляю: " << data->arg1 << " + " << data->arg2
                 << " = " << data->result << endl;
            data->state = STATE_DONE;
            LeaveCriticalSection(&cs);
        } else {
            LeaveCriticalSection(&cs);
            Sleep(1);
        }
    }

    UnmapViewOfFile(data);
    return 0;
}

// Служебный поток 3: Квадратный корень
DWORD WINAPI ThreadSqrt(LPVOID lpParam) {
    HANDLE hMapFile = (HANDLE)lpParam;
    Data* data = (Data*)MapViewOfFile(hMapFile, FILE_MAP_ALL_ACCESS, 0, 0, sizeof(Data));
    if (data == NULL) {
        cout << "[ThreadSqrt] Ошибка MapViewOfFile: " << GetLastError() << endl;
        return 1;
    }

    EnterCriticalSection(&cs);
    cout << "[ThreadSqrt] Поток запущен (ID: " << GetCurrentThreadId() << ")" << endl;
    LeaveCriticalSection(&cs);

    while (true) {
        EnterCriticalSection(&cs);
        if (data->state == STATE_EXIT) {
            cout << "[ThreadSqrt] Завершение работы." << endl;
            LeaveCriticalSection(&cs);
            break;
        }
        if (data->state == STATE_SQRT) {
            data->result = (data->arg1 >= 0) ? sqrt(data->arg1) : 0.0;
            cout << "[ThreadSqrt] Вычисляю: sqrt(" << data->arg1 << ") = "
                 << data->result << endl;
            data->state = STATE_DONE;
            LeaveCriticalSection(&cs);
        } else {
            LeaveCriticalSection(&cs);
            Sleep(1);
        }
    }

    UnmapViewOfFile(data);
    return 0;
}

// Вспомогательная функция главного потока для постановки задачи и ожидания ответа
double ExecuteTask(Data* data, TaskState op, double x, double y) {
    EnterCriticalSection(&cs);
    data->arg1 = x;
    data->arg2 = y;
    data->state = op;
    LeaveCriticalSection(&cs);

    while (true) {
        EnterCriticalSection(&cs);
        if (data->state == STATE_DONE) {
            double res = data->result;
            data->state = STATE_IDLE;
            LeaveCriticalSection(&cs);
            return res;
        }
        LeaveCriticalSection(&cs);
        Sleep(1);
    }
}

int main() {
    SetConsoleOutputCP(CP_UTF8);
    SetConsoleCP(CP_UTF8);

    double a, b;
    cout << "[Main] Вычисление гипотенузы c = sqrt(a^2 + b^2)" << endl;
    cout << "Введите катет a: ";
    cin >> a;
    cout << "Введите катет b: ";
    cin >> b;

    if (a <= 0 || b <= 0) {
        cout << "[Main] Ошибка: длины катетов должны быть положительными." << endl;
        return 1;
    }

    // 1. Создаём обычный файл на диске для проецирования в память
    HANDLE hFile = CreateFileA(
        "shared_data.dat",
        GENERIC_READ | GENERIC_WRITE,
        FILE_SHARE_READ | FILE_SHARE_WRITE,
        NULL,
        CREATE_ALWAYS,
        FILE_ATTRIBUTE_NORMAL,
        NULL
    );
    if (hFile == INVALID_HANDLE_VALUE) {
        cout << "[Main] Ошибка CreateFile: " << GetLastError() << endl;
        return 1;
    }

    // 2. Создаём объект отображения файла в память
    HANDLE hMapFile = CreateFileMappingA(
        hFile,
        NULL,
        PAGE_READWRITE,
        0,
        sizeof(Data),
        "HypotenuseMapping"
    );
    if (hMapFile == NULL) {
        cout << "[Main] Ошибка CreateFileMapping: " << GetLastError() << endl;
        CloseHandle(hFile);
        return 1;
    }

    // 3. Отображаем файл на адресное пространство процесса
    Data* data = (Data*)MapViewOfFile(hMapFile, FILE_MAP_ALL_ACCESS, 0, 0, sizeof(Data));
    if (data == NULL) {
        cout << "[Main] Ошибка MapViewOfFile: " << GetLastError() << endl;
        CloseHandle(hMapFile);
        CloseHandle(hFile);
        return 1;
    }

    // Инициализируем общую структуру и критическую секцию
    data->arg1 = 0.0;
    data->arg2 = 0.0;
    data->result = 0.0;
    data->state = STATE_IDLE;
    InitializeCriticalSection(&cs);

    // 4. Запускаем 3 служебных потока, передавая им дескриптор отображения
    HANDLE hThreads[3];
    DWORD threadIDs[3];
    hThreads[0] = CreateThread(NULL, 0, ThreadMult, (LPVOID)hMapFile, 0, &threadIDs[0]);
    hThreads[1] = CreateThread(NULL, 0, ThreadAdd,  (LPVOID)hMapFile, 0, &threadIDs[1]);
    hThreads[2] = CreateThread(NULL, 0, ThreadSqrt, (LPVOID)hMapFile, 0, &threadIDs[2]);

    for (int i = 0; i < 3; i++) {
        if (hThreads[i] == NULL) {
            cout << "[Main] Ошибка CreateThread: " << GetLastError() << endl;
            return 1;
        }
    }

    // 5. Пошагово выполняем вычисления через служебные потоки
    double a_sq = ExecuteTask(data, STATE_MULT, a, a);
    double b_sq = ExecuteTask(data, STATE_MULT, b, b);
    double sum  = ExecuteTask(data, STATE_ADD, a_sq, b_sq);
    double c    = ExecuteTask(data, STATE_SQRT, sum, 0.0);

    // 6. Завершаем служебные потоки
    EnterCriticalSection(&cs);
    data->state = STATE_EXIT;
    LeaveCriticalSection(&cs);

    WaitForMultipleObjects(3, hThreads, TRUE, INFINITE);

    cout << "\n[Main] Итоговый результат: c = " << c << endl;

    // 7. Освобождаем все ресурсы
    for (int i = 0; i < 3; i++) {
        CloseHandle(hThreads[i]);
    }
    DeleteCriticalSection(&cs);
    UnmapViewOfFile(data);
    CloseHandle(hMapFile);
    CloseHandle(hFile);

    return 0;
}