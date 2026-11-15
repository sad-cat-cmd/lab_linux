#include "signals.hpp"

namespace signals {
    ExceptionSignal::ExceptionSignal(const std::string & msgErr,
                                     const int codeErr)
                                                     : msgErr(msgErr),
                                                       codeErr(codeErr)
    {}
    std::string ExceptionSignal::getMsgErr() noexcept
    {
        return this->msgErr;
    }
    int ExceptionSignal::getCodeErr() noexcept
    {
        return this->codeErr;
    }

    sig_atomic_t SignalsHandler::gotSigint = 0;

    void SignalsHandler::printPendingSignals()
    {
        sigset_t pending;
        // заполняет pending текущими ждущими сигналами
        if (sigpending(&pending) == -1) {
            throw ExceptionSignal(std::string("sigpending: ") + strerror(errno),
                                  -1);
        }
        std::cout << "signals awaiting processing:\n";
        bool any = false;
        // цикл перебора всех возможных номеров сигналов 
        for (int sig = 1; sig < NSIG; ++sig) {
            // входит ли в pending набор (1  да, 0 - нет, -1 - ошибка)
            if (sigismember(&pending, sig) == 1) {
                any = true;
                // номер сигнала + описание сигнала
                std::cout << "  " << sig << " (" << strsignal(sig) << ")\n";
            }
        }
        if (!any) {
            std::cout << "0 signals\n";
        }
    }
    void SignalsHandler::setHandler()
    {
        struct sigaction sa;
        std::memset(&sa, 0, sizeof(sa));
        sa.sa_handler = onSigint;
        // запрет сигналов во время обработчика
        sigemptyset(&sa.sa_mask);
        // сброс флагов для обработчика
        sa.sa_flags = 0;
        // установка обработчика
        if (sigaction(SIGINT, &sa, nullptr) == -1) {
            throw ExceptionSignal(std::string("sigaction: ") + strerror(errno),
                                  -1);
        }        
    }
    bool SignalsHandler::isSetSigint() noexcept
    {
        if (gotSigint == 1) {
            return true;
        }
        return false;
    }
    void SignalsHandler::onSigint (int signo){
        gotSigint = 1;
    }
    void SignalsHandler::maskSignals(sigset_t & mask)
    {
        // установка маски
        if (sigprocmask(SIG_BLOCK, &mask, nullptr) == -1) {
            throw ExceptionSignal(std::string("sigprocmask: ") + strerror(errno),
                                  -1);
        }
    }
}