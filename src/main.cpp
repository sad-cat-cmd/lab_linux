#include "seance.hpp"

std::string sharedString = std::string("ABCDEFGD");

inline void printErr(const std::string & msgErr,
                     int codeErr)
{
    std::cout << msgErr << "\n" << codeErr << std::endl;
}

int main() {
        const int N = 5;
    std::vector<pid_t> children;

    for (int i = 1; i <= N; ++i) {
        pid_t pid = fork();
        // ошибка создания
        if (pid == -1) { perror("fork"); return 1; }

        // подпроцесс
        if (pid == 0) {
            // 1 и 3 — лидеры новых сеансов;
            // 2,4,5 - лидеры групп
            try {
                if (i == 1 || i == 3) {
                    seance::ProcessWithSeance::createSeanse();
                } else {
                    seance::ProcessWithGroup::createGroup();
                }
                // дождаться прочтения главным процессом
                pause();
                _exit(0);
            }
            catch (seance::ExceptionGroup & excGroup) {
                printErr(excGroup.getMsgErr(),
                         excGroup.getCodeErr());
            }
            catch (seance::ExceptionSeance & excSeance) {
                printErr(excSeance.getMsgErr(),
                         excSeance.getCodeErr());
            }
            
        }
        // родитель
        children.push_back(pid);
    }

    // Зависание на время выполнения системных функций из подпроцессов
    sleep(1);

    std::cout << "N\tPID\tSID\tPGID\n";
    for (int i = 0; i < N; ++i) {
        pid_t pid = children[i];
        pid_t sid = getsid(pid);
        pid_t pgid = getpgid(pid);
        if (sid == -1 || pgid == -1) {
            std::cerr << "getsid/getpgid(" << pid << "): "
                      << strerror(errno) << "\n";
            continue;
        }
        std::cout << (i + 1) << "\t" << pid << "\t" << sid << "\t" << pgid << "\n";
    }

    // Завершить потомков 
    for (pid_t pid : children) {
        kill(pid, SIGTERM);
    }
    for (int i = 0; i < N; ++i) {
        wait(nullptr);
    }
    return 0;
}
