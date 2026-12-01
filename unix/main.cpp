#include <iostream>
#include <unistd.h>
#include <fcntl.h>
#include <signal.h>
#include <sys/types.h>
#include <sys/stat.h>
#include <sys/wait.h>
#include <cstdio>

using namespace std;

/* Вариант: 8 (BFJK)
* A – независимые процессы (fork(), execv(), wait());
* F – сигналы (kill(), sigaction(), sigemptyset());
* I – именованные каналы FIFO (mkfifo(), open(), read(), write(), unlink());
* M – диагональ комнаты по трём размерам; d = sqrt(a^2 + b^2 + c^2)
*/

struct TaskMsg {
    double arg1;
    double arg2;
};

volatile sig_atomic_t got_reply = 0;

void handle_reply(int sig) {
    (void)sig;
    got_reply = 1;
}

// fork() + execv()
pid_t spawn_worker(const char* path) {
    pid_t pid = fork();
    if (pid < 0) {
        perror("[Main] fork");
        return -1;
    }
    if (pid == 0) {
        char prog[64];
        snprintf(prog, sizeof(prog), "%s", path);
        char* args[] = { prog, NULL };
        execv(path, args);
        perror("[Main] execv");
        _exit(1);
    }
    return pid;
}

// FIFO + уведомление сигналом + чтение ответа
double run_task(pid_t worker_pid, int fd_req, int fd_res, double x, double y) {
    TaskMsg msg{ x, y };
    got_reply = 0;

    if (write(fd_req, &msg, sizeof(msg)) != sizeof(msg)) {
        perror("[Main] write");
    }
    kill(worker_pid, SIGUSR1);

    while (!got_reply) {
        usleep(1000);
    }

    double result = 0.0;
    if (read(fd_res, &result, sizeof(result)) != sizeof(result)) {
        perror("[Main] read");
    }
    return result;
}

int main() {
    double a, b, c;
    cout << "[Main PID=" << getpid() << "] Диагональ комнаты d = sqrt(a^2 + b^2 + c^2)" << endl;
    cout << "Введите размеры a, b, c: ";
    if (!(cin >> a >> b >> c) || a <= 0 || b <= 0 || c <= 0) {
        cout << "[Main] Ошибка: размеры должны быть положительными числами." << endl;
        return 1;
    }

    const char* fifos[6] = {
        "/tmp/fifo_mult_req", "/tmp/fifo_mult_res",
        "/tmp/fifo_add_req",  "/tmp/fifo_add_res",
        "/tmp/fifo_sqrt_req", "/tmp/fifo_sqrt_res"
    };

    // Удаляем старые каналы (если остались) и создаём новые
    for (int i = 0; i < 6; i++) {
        unlink(fifos[i]);
        if (mkfifo(fifos[i], 0666) < 0) {
            perror("[Main] mkfifo");
            return 1;
        }
    }

    // Регистрируем обработчик ответа от служебных процессов
    struct sigaction sa{};
    sigemptyset(&sa.sa_mask);
    sa.sa_handler = handle_reply;
    sa.sa_flags = SA_RESTART;
    sigaction(SIGUSR1, &sa, NULL);

    // Запускаем 3 независимых процесса
    pid_t pid_mult = spawn_worker("./mult");
    pid_t pid_add  = spawn_worker("./add");
    pid_t pid_sqrt = spawn_worker("./sqrt");

    // Открываем каналы
    int fd_mult_req = open(fifos[0], O_WRONLY);
    int fd_mult_res = open(fifos[1], O_RDONLY);
    int fd_add_req  = open(fifos[2], O_WRONLY);
    int fd_add_res  = open(fifos[3], O_RDONLY);
    int fd_sqrt_req = open(fifos[4], O_WRONLY);
    int fd_sqrt_res = open(fifos[5], O_RDONLY);

    // Выполняем вычисления по шагам
    double a2  = run_task(pid_mult, fd_mult_req, fd_mult_res, a, a);
    double b2  = run_task(pid_mult, fd_mult_req, fd_mult_res, b, b);
    double c2  = run_task(pid_mult, fd_mult_req, fd_mult_res, c, c);
    double ab  = run_task(pid_add,  fd_add_req,  fd_add_res,  a2, b2);
    double sum = run_task(pid_add,  fd_add_req,  fd_add_res,  ab, c2);
    double d   = run_task(pid_sqrt, fd_sqrt_req, fd_sqrt_res, sum, 0.0);

    // Посылаем сигнал завершения всем служебным процессам
    kill(pid_mult, SIGUSR2);
    kill(pid_add,  SIGUSR2);
    kill(pid_sqrt, SIGUSR2);

    // Ждём завершения дочерних процессов (чтобы не оставались зомби-процессы)
    for (int i = 0; i < 3; i++) {
        wait(NULL);
    }

    cout << "\n[Main] Итоговый результат: d = " << d << endl;

    // Закрываем дескрипторы и удаляем каналы FIFO
    close(fd_mult_req); close(fd_mult_res);
    close(fd_add_req);  close(fd_add_res);
    close(fd_sqrt_req); close(fd_sqrt_res);
    for (int i = 0; i < 6; i++) {
        unlink(fifos[i]);
    }

    return 0;
}