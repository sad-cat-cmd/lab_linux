/**
 * @file signals.hpp
 * @brief Утилиты для работы с сигналами: маскирование, обработчик SIGINT,
 *        вывод сигналов, ждущих обработки.
 *
 * Заголовочный файл объявляет namespace signals, содержащий:
 *  - класс исключения ExceptionSignal;
 *  - класс SignalsHandler со статическими методами установки обработчика
 *    SIGINT, маскирования сигналов и вывода pending-сигналов.
 *
 * Используются функции:
 * sigaction(2), sigprocmask(2), sigfillset(2), sigdelset(2),
 * sigpending(2), sigismember(2), pause(2), strsignal(3).
 */

#ifndef SIGNALS_HPP
#define SIGNALS_HPP

#include <iostream>
#include <cstring>
#include <cerrno>

#include <csignal>
#include <unistd.h>

/**
 * @namespace signals
 * @brief Пространство имён для работы с сигналами.
 */
namespace signals {

    /**
     * @class ExceptionSignal
     * @brief Исключение для ошибок работы с сигналами.
     *
     * Наследуется от std::exception. Хранит текстовое сообщение об ошибке
     * и код ошибки (значение errno на момент возникновения исключения).
     */
    class ExceptionSignal : public std::exception
    {
        private:
        /** @brief Текстовое описание ошибки. */
        std::string msgErr;

        /** @brief Код ошибки (errno). */
        int codeErr;

        public:
        /**
         * @brief Конструктор исключения.
         * @param msgErr Текстовое описание ошибки.
         * @param codeErr Код ошибки (обычно errno).
         */
        ExceptionSignal(const std::string & msgErr,
                        const int codeErr);

        /**
         * @brief Получить текстовое описание ошибки.
         * @return Строка с описанием ошибки.
         * @note Метод помечен noexcept — не бросает исключений.
         */
        std::string getMsgErr() noexcept;

        /**
         * @brief Получить код ошибки.
         * @return Код ошибки (значение errno).
         * @note Метод помечен noexcept — не бросает исключений.
         */
        int getCodeErr() noexcept;
    };

    /**
     * @class SignalsHandler
     * @brief Класс для работы с сигналами: установка обработчика SIGINT,
     *        маскирование сигналов, вывод pending-сигналов.
     *
     * Все методы статические — объекты класса создавать не обязательно.
     * Хранит статический флаг gotSigint (volatile sig_atomic_t), который
     * выставляется обработчиком SIGINT в 1.
     */
    class SignalsHandler {
        private:
        /**
         * @brief Флаг: пришёл ли SIGINT (0 — нет, 1 — да).
         *
         * Тип volatile sig_atomic_t гарантирует, что запись/чтение
         * не будут оптимизированы компилятором и не будут прерваны
         * (атомарны для обработчика сигнала).
         */
        static sig_atomic_t gotSigint;

        /**
         * @brief Обработчик SIGINT (async-signal-safe).
         *
         * Выставляет флаг gotSigint = 1. Не выполняет никаких
         * не-async-signal-safe операций (без std::cout, malloc и т.п.).
         *
         * @param signo Номер полученного сигнала (SIGINT).
         */
        static void onSigint(int signo);

        public:
        /**
         * @brief Конструктор по умолчанию.
         * @note Класс не хранит состояния (все методы статические);
         *       конструктор создаётся компилятором по умолчанию.
         */
        SignalsHandler() noexcept = default;

        /**
         * @brief Деструктор.
         * @note Не выполняет никаких действий; создаётся компилятором
         *       по умолчанию.
         */
        ~SignalsHandler() noexcept = default;

        /**
         * @brief Заблокировать сигналы из набора mask.
         *
         * Вызывает sigprocmask(2) с флагом SIG_BLOCK: сигналы из mask
         * добавляются к маске процесса и перестают доставляться
         * (копятся в pending). SIGKILL и SIGSTOP заблокировать нельзя —
         * ядро игнорирует их в маске.
         *
         * @param mask Набор сигналов для блокировки (sigset_t).
         * @throw ExceptionSignal Если sigprocmask(2) вернул -1
         *        (например, EINVAL — неверный набор).
         */
        static void maskSignals(sigset_t & mask);

        /**
         * @brief Вывести список сигналов, ждущих обработки (pending).
         *
         * Вызывает sigpending(2) для получения текущего pending-набора,
         * затем перебирает все номера сигналов от 1 до NSIG-1 и для каждого
         * проверяет sigismember(2). Если сигнал входит в pending-набор,
         * выводит его номер и описание (strsignal(3)). Если pending пуст,
         * выводит "0 signals".
         *
         * @throw ExceptionSignal Если sigpending(2) вернул -1.
         *
         * @note Вывод выполняется в std::cout. Метод должен вызываться
         *       из обычного контекста (main), а не из обработчика сигнала
         *       (std::cout не async-signal-safe).
         */
        static void printPendingSignals();

        /**
         * @brief Установить обработчик SIGINT.
         *
         * Заполняет struct sigaction: sa_handler = onSigint,
         * sa_mask пустая (sigemptyset), sa_flags = 0 (без SA_RESTART —
         * чтобы pause(2) прерывался сигналом). Вызывает sigaction(2)
         * для SIGINT.
         *
         * @throw ExceptionSignal Если sigaction(2) вернул -1.
         *
         * @note Обработчик устанавливается ДО маскирования (maskSignals),
         *       иначе SIGINT между этими вызовами убьёт процесс
         *       по умолчанию.
         */
        static void setHandler();

        /**
         * @brief Проверить, пришёл ли SIGINT.
         * @return true, если обработчик SIGINT уже сработал
         *         (gotSigint == 1), иначе false.
         * @note Метод помечен noexcept — не бросает исключений.
         *       Используется в цикле ожидания: while (!isSetSigint()) pause();
         */
        static bool isSetSigint() noexcept;
    };
}

#endif // SIGNALS_HPP