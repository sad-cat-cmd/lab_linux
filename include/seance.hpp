/**
 * @file seance.hpp
 * @brief Утилиты для работы с сеансами и группами процессов.
 *
 * Заголовочный файл объявляет namespace seance, содержащий:
 *  - классы исключений ExceptionSeance (базовый), ExceptionGroup;
 *  - ProcessWithSeance — обёртка над setsid(2);
 *  - ProcessWithGroup — обёртка над setpgid(2);
 *  - MainProcess — заготовка для родительского процесса.
 *
 * Используются функции:
 * setsid(2), getsid(2), setpgid(2), getpgid(2).
 */

#ifndef SEANCE_HPP
#define SEANCE_HPP

#include <iostream>
#include <cstring>
#include <cerrno>
#include <string>
#include <vector>

#include <unistd.h>
#include <sys/types.h>
#include <sys/wait.h>

/**
 * @namespace seance
 * @brief Пространство имён для работы с сеансами и группами процессов.
 */
namespace seance {

    /**
     * @class ExceptionSeance
     * @brief Базовое исключение для ошибок работы с сеансами.
     *
     * Наследуется от std::exception. Хранит текстовое сообщение об ошибке
     * и код ошибки (значение errno на момент возникновения исключения).
     */
    class ExceptionSeance : public std::exception
    {
        protected:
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
        ExceptionSeance(const std::string & msgErr,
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
     * @class ExceptionGroup
     * @brief Исключение для ошибок работы с группами процессов.
     *
     * Наследуется от ExceptionSeance, переиспользует поля msgErr и codeErr.
     */
    class ExceptionGroup : public ExceptionSeance {
        public:
        /**
         * @brief Конструктор исключения групп процессов.
         * @param msgErr Текстовое описание ошибки.
         * @param codeErr Код ошибки (обычно errno).
         */
        ExceptionGroup(const std::string & msgErr,
                       const int codeErr);
    };

    /**
     * @class ProcessWithSeance
     * @brief Обёртка над setsid(2): создать новый сеанс.
     *
     * После вызова процесс становится лидером нового сеанса и новой
     * группы (PID = SID = PGID). Используется для потомков 1 и 3.
     */
    class ProcessWithSeance {
        public:
        /**
         * @brief Создать новый сеанс (setsid).
         *
         * Вызывает setsid(2). При успехе процесс становится лидером
         * нового сеанса и группы (PID = SID = PGID).
         *
         * @throw ExceptionSeance Если setsid(2) вернул -1
         *        (например, EPERM — процесс уже лидер группы).
         */
        static void createSeanse();
    };

    /**
     * @class ProcessWithGroup
     * @brief Обёртка над setpgid(2): создать новую группу в текущей сессии.
     *
     * После вызова процесс становится лидером новой группы
     * (PGID = PID), сеанс не меняется (SID наследуется).
     * Используется для потомков 2, 4, 5.
     */
    class ProcessWithGroup {
        public:
        /**
         * @brief Создать новую группу (setpgid(0, 0)).
         *
         * Вызывает setpgid(0, 0). При успехе процесс становится лидером
         * новой группы в текущей сессии (PGID = PID, SID не меняется).
         *
         * @throw ExceptionGroup Если setpgid(2) вернул -1
         *        (например, EPERM — нельзя переместить в другую сессию).
         */
        static void createGroup();
    };
}

#endif // SEANCE_HPP