/**
 * @file timer.hpp
 * @brief Утилиты для измерения времени и работы с файлами (запись/чтение).
 *
 * Заголовочный файл объявляет namespace timer, содержащий:
 *  - класс исключения ExceptionTimer (базовый);
 *  - класс ExceptionFileWork (наследник, для ошибок файловых операций);
 *  - класс SecondTimer — измерение интервалов в секундах (time(2));
 *  - класс FileWorker — статические методы записи/чтения 1 GiB данных.
 *
 * Используются функции:
 * time(2), open(2), write(2), read(2), close(2).
 */

#ifndef TIMER_HPP
#define TIMER_HPP

#include <iostream>
#include <cstring>
#include <cerrno>
#include <time.h>
#include <sys/types.h>
#include <sys/stat.h>
#include <fcntl.h>
#include <unistd.h>

/**
 * @namespace timer
 * @brief Пространство имён для измерения времени и файловых операций.
 */
namespace timer {

    /**
     * @class ExceptionTimer
     * @brief Базовое исключение для ошибок таймера и файловых операций.
     *
     * Наследуется от std::exception. Хранит текстовое сообщение об ошибке
     * и код ошибки (значение errno на момент возникновения исключения).
     */
    class ExceptionTimer : public std::exception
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
        ExceptionTimer(const std::string & msgErr,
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
     * @class ExceptionFileWork
     * @brief Исключение для ошибок файловых операций (open/write/read/close).
     *
     * Наследуется от ExceptionTimer, переиспользует поля msgErr и codeErr.
     */
    class ExceptionFileWork : public ExceptionTimer {
        public:
        /**
         * @brief Конструктор исключения файловых операций.
         * @param msgErr Текстовое описание ошибки.
         * @param codeErr Код ошибки (обычно errno).
         */
        ExceptionFileWork(const std::string & msgErr,
                          const int codeErr);
    };

    /**
     * @class SecondTimer
     * @brief Измерение интервала времени в секундах через time(2).
     *
     * В конструкторе запоминает время старта (time(2)), в деструкторе —
     * время окончания. Разница (difftime) — длительность в секундах.
     *
     * @note Гранулярность time(2) — 1 секунда: операции короче секунды
     *       дают разницу 0. Для точных замеров используйте
     *       clock_gettime(CLOCK_MONOTONIC).
     */
    class SecondTimer {
        private:
        /** @brief Время старта (time(2) в конструкторе). */
        time_t startTime;

        /** @brief Время окончания (time(2) в деструкторе). */
        time_t endTime;

        /** @brief Имя задачи (для вывода/логирования). */
        std::string nameTask;

        public:
        /**
         * @brief Конструктор: запоминает время старта.
         * @param nameTask Имя задачи (например, "Write" или "Read").
         */
        SecondTimer(const std::string & nameTask) noexcept;

        /**
         * @brief Деструктор: запоминает время окончания.
         *
         * @note Деструктор не должен бросать исключений — noexcept.
         *       Для получения разницы нужно сохранить startTime/endTime
         *       до разрушения объекта (или добавить метод elapsed()).
         */
        ~SecondTimer() noexcept;
    };

    /**
     * @class FileWorker
     * @brief Статические методы записи и чтения 1 GiB данных.
     *
     * Использует статические поля fileName (имя файла), writeContent
     * (строка для записи) и countRecord (сколько раз записать строку,
     * чтобы получить ~1 GiB). Методы writeGiBInFile/readGiBFromFile
     * работают через open/write/read/close.
     */
    class FileWorker {
        public:
        /** @brief Имя файла для записи/чтения (по умолчанию "big_file.txt"). */
        static std::string fileName;

        /** @brief Строка, которая записывается countRecord раз. */
        static std::string writeContent;

        /**
         * @brief Сколько раз записать writeContent, чтобы получить ~1 GiB.
         *
         * Для строки "Hello, world!\n" (14 байт): 1 GiB / 14 ≈ 76 695 845.
         */
        static u_int32_t countRecord;

        /**
         * @brief Записать ~1 GiB данных в файл fileName.
         *
         * Открывает файл через open(O_WRONLY|O_CREAT|O_TRUNC, 0644),
         * в цикле countRecord раз пишет writeContent через write(2),
         * закрывает через close(2).
         *
         * @throw ExceptionFileWork Если open/write/close вернули ошибку
         *        (errno сохраняется до close).
         *
         * @note Без fsync данные остаются в page cache; для честного
         *       замера времени записи добавьте fsync(2) перед close.
         */
        static void writeGiBInFile();

        /**
         * @brief Прочитать ~1 GiB данных из файла fileName.
         *
         * Открывает файл через open(O_RDONLY), читает блоками (например,
         * 4 КиБ) через read(2) до EOF (read вернул 0), закрывает через
         * close(2).
         *
         * @throw ExceptionFileWork Если open/read/close вернули ошибку.
         *
         * @note После записи данные могут быть в page cache — чтение
         *       пойдёт из памяти (быстро, time(2) покажет 0). Для
         *       честного замера сбросьте кэш или читайте другой файл.
         */
        static void readGiBFromFile();
    };
}

#endif // TIMER_HPP