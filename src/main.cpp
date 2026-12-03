#include "semaphore.hpp"

std::string sharedString = std::string("ABCDEFGD");

inline void printErr(const std::string & msgErr,
                     int codeErr)
{
    std::cout << msgErr << "\n" << codeErr << std::endl;
}

int main() {
    try {
        semaphore::Semaphore sharedSem = semaphore::Semaphore();
        semaphore::SharedMemory sharedMem = semaphore::SharedMemory(sharedString);;

        pid_t pid = fork();
        // подпроцесс
        if (pid == 0) {
            int result = 0;
            while (result != -1) {
                result = semaphore::Worker::workSharedMemory(sharedMem,
                                                            sharedSem);
            }
            return 1;
        // основной процесс
        } else if (pid > 0) {
            int result = 0;
            while (result != -1) {
                result = semaphore::Worker::workSharedMemory(sharedMem,
                                                    sharedSem);
            }
            sharedMem.printState();
        } else {
            perror("Error with fork");
            return -3;
        }
    }
    catch (semaphore::ExceptionSharedMemory & excSHM) {
        printErr(excSHM.getMsgErr(),
                 excSHM.getCodeErr());
        return -2;
    }
    catch (semaphore::ExceptionSemaphore & excSem) {
        printErr(excSem.getMsgErr(),
                excSem.getCodeErr());
        return -1;
    }

    for (int i = 0; i < 1; i++) {
        int status = 0;
        // ждать всех + статус завершения в status + родитель спит
        pid_t done = waitpid(-1, &status, 0);
        if (done == -1) {
            if (errno == ECHILD) {
                break; 
            }   // больше нет детей
            std::cerr << "waitpid: " << strerror(errno) << "\n";
        }
    return 0;
    }
}
