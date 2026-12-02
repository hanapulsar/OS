#include <iostream>
#include <cmath>
#include <unistd.h>
#include <fcntl.h>
#include <signal.h>
#include <sys/types.h>
#include <cstdio>

using namespace std;

struct TaskMsg {
    double arg1;
    double arg2;
};

volatile sig_atomic_t got_task = 0;
volatile sig_atomic_t need_exit = 0;

void handle_usr1(int sig) {
    (void)sig;
    got_task = 1;
}

void handle_usr2(int sig) {
    (void)sig;
    need_exit = 1;
}

int main() {
    struct sigaction sa1{}, sa2{};
    sigemptyset(&sa1.sa_mask);
    sa1.sa_handler = handle_usr1;
    sa1.sa_flags = SA_RESTART;
    sigaction(SIGUSR1, &sa1, NULL);

    sigemptyset(&sa2.sa_mask);
    sa2.sa_handler = handle_usr2;
    sa2.sa_flags = SA_RESTART;
    sigaction(SIGUSR2, &sa2, NULL);

    int fd_req = open("/tmp/fifo_sqrt_req", O_RDONLY);
    int fd_res = open("/tmp/fifo_sqrt_res", O_WRONLY);
    if (fd_req < 0 || fd_res < 0) {
        perror("[Sqrt] open");
        return 1;
    }

    cout << "[Sqrt PID=" << getpid() << "] Запущен." << endl;

    while (!need_exit) {
        pause();
        if (need_exit) break;
        if (got_task) {
            got_task = 0;
            TaskMsg msg{};
            if (read(fd_req, &msg, sizeof(msg)) == sizeof(msg)) {
                double res = (msg.arg1 >= 0) ? sqrt(msg.arg1) : 0.0;
                cout << "[Sqrt PID=" << getpid() << "] Вычисляю: sqrt("
                     << msg.arg1 << ") = " << res << endl;
                write(fd_res, &res, sizeof(res));
                kill(getppid(), SIGUSR1);
            }
        }
    }

    cout << "[Sqrt PID=" << getpid() << "] Завершение работы." << endl;
    close(fd_req);
    close(fd_res);
    return 0;
}