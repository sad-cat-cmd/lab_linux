#include "signals.hpp"
#include <list>

inline void printErr(const std::string & msgErr,
                     int codeErr)
{
    std::cout << msgErr << "\n" << codeErr << std::endl;
}

int main() {
    sigset_t mask;

    // добавляем все сигналы в маску
    if (sigfillset(&mask) == -1) {
        printErr("sigfillset: " + std::string(strerror(errno)),
                 -1);
        return 1;
    }
    // удаляем из маски SIGINT
    if (sigdelset(&mask, SIGINT) == -1) {
        std::cerr << "sigdelset: " << strerror(errno) << "\n";
        return 1;
    }
    signals::SignalsHandler::maskSignals(mask);

    signals::SignalsHandler::setHandler();
    std::cout << "PID: " << getpid() << "\n";
    std::cout << "All signals, without SIGINI locked.\n";
    std::cout << "Will send SIGINIT (Ctrl + C) to print pending signals.\n";

    while (signals::SignalsHandler::isSetSigint() == false) {
        pause();
    }

    signals::SignalsHandler::printPendingSignals();
    return 0;
}