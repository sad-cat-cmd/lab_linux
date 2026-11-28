#include "pipes.hpp"

inline void printErr(const std::string & msgErr,
                     int codeErr)
{
    std::cout << msgErr << "\n" << codeErr << std::endl;
}

int main() {
    try {
        pipes::Process beginProcess = pipes::Process(nullptr);
    }
    catch (pipes::ExceptionProcess & excProcess) {
        printErr(excProcess.getMsgErr(),
                 excProcess.getCodeErr());
    }
    catch (pipes::ExceptionFileWork & excProcess) {
        printErr(excProcess.getMsgErr(),
                 excProcess.getCodeErr());
    }
    catch (pipes::ExceptionPipe & excPipe) {
        printErr(excPipe.getMsgErr(),
                 excPipe.getCodeErr());
    }
    for (int i = 0; i < 5; i++) {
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