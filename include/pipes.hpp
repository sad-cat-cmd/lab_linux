/**
 * @file pipes.hpp
 * @brief Утилиты для работы с каналами (pipe) и процессами: цепочка из
 *        N процессов, передающих строку через pipe, с редактированием
 *        одного символа на каждом шаге.
 *
 * Заголовочный файл объявляет namespace pipes, содержащий:
 *  - классы исключений ExceptionPipe (базовый), ExceptionFileWork,
 *    ExceptionProcess;
 *  - CmdWriter — потокобезопасный вывод в std::cout (мьютекс);
 *  - Pipe — обёртка над pipe(2) (два fd, закрытие);
 *  - Process — логика цепочки процессов (fork + pipe + edit);
 *  - SharedFile — работа с in.txt/out.txt (create/read/write).
 *
 * Используются функции:
 * pipe(2), fork(2), read(2), write(2), close(2), open(2), getpid(2).
 */

#ifndef PIPES_HPP
#define PIPES_HPP

#include <iostream>
#include <string>
#include <cstring>
#include <cerrno>
#include <stdexcept>
#include <fcntl.h>
#include <mutex>
#include <thread>
#include <unistd.h>     // fork(), execvp()
#include <sys/wait.h>   // waitpid()
#include <memory>

/**
 * @namespace pipes
 * @brief Пространство имён для работы с каналами и процессами.
 */
namespace pipes {

    /**
     * @class ExceptionPipe
     * @brief Базовое исключение для ошибок работы с каналами и процессами.
     *
     * Наследуется от std::exception. Хранит текстовое сообщение об ошибке
     * и код ошибки (значение errno на момент возникновения исключения).
     */
    class ExceptionPipe : public std::exception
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
        ExceptionPipe(const std::string & msgErr,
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
     * Наследуется от ExceptionPipe, переиспользует поля msgErr и codeErr.
     */
    class ExceptionFileWork : public ExceptionPipe {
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
     * @class ExceptionProcess
     * @brief Исключение для ошибок создания/работы процессов (fork).
     *
     * Наследуется от ExceptionPipe, переиспользует поля msgErr и codeErr.
     */
    class ExceptionProcess : public ExceptionPipe {
        public:
        /**
         * @brief Конструктор исключения процессов.
         * @param msgErr Текстовое описание ошибки.
         * @param codeErr Код ошибки (обычно errno или PID).
         */
        ExceptionProcess(const std::string & msgErr,
                         const int codeErr);
    };

    /**
     * @class CmdWriter
     * @brief Потокобезопасный вывод строк в std::cout.
     *
     * Использует статический std::mutex, чтобы вывод из разных процессов
     * (после fork) не перемешивался. На практике после fork мьютекс
     * у каждого процесса свой (COW), но для одного процесса — защита
     * от гонок между потоками.
     */
    class CmdWriter
    {
    private:
        /** @brief Мьютекс для синхронизации вывода. */
        static std::mutex mutex;
    public:
        /**
         * @brief Вывести строку в std::cout под мьютексом.
         * @param str Строка для вывода.
         * @note Метод помечен noexcept — не бросает исключений.
         */
        static void writeInfo(const std::string & str) noexcept;
    };

    /**
     * @class Pipe
     * @brief Обёртка над анонимным каналом pipe(2).
     *
     * Хранит два файловых дескриптора: fd[0] — read end, fd[1] — write end.
     * В конструкторе вызывает pipe(2), в деструкторе закрывает оба конца
     * (если они не -1).
     */
    class Pipe {
        private:
        /** @brief Дескрипторы канала: fd[0] — чтение, fd[1] — запись. */
        int fd[2];
        public:
        /**
         * @brief Получить read end (fd[0]).
         * @return Файловый дескриптор для чтения.
         */
        int getFdOnRead() noexcept;

        /**
         * @brief Получить write end (fd[1]).
         * @return Файловый дескриптор для записи.
         */
        int getFdOnWrite() noexcept;

        /**
         * @brief Закрыть read end (fd[0]), если он открыт.
         * @note После закрытия fd[0] = -1 (защита от повторного close).
         */
        void closeFdRead() noexcept;

        /**
         * @brief Закрыть write end (fd[1]), если он открыт.
         * @note После закрытия fd[1] = -1 (защита от повторного close).
         */
        void closeFdWrite() noexcept;

        /**
         * @brief Конструктор: создаёт канал через pipe(2).
         * @note Если pipe(2) вернул ошибку — fd остаются неинициализированными
         *       (проверка ошибки — на вызывающем).
         */
        Pipe() noexcept;

        /**
         * @brief Деструктор: закрывает оба конца канала.
         * @note noexcept — не бросает исключений.
         */
        ~Pipe() noexcept;
    };

    /**
     * @class Process
     * @brief Логика цепочки процессов: fork + pipe + редактирование символа.
     *
     * Каждый процесс:
     *  - читает строку из pipe (или из in.txt для первого);
     *  - редактирует один символ (по номеру процесса);
     *  - пишет строку в новый pipe (или в out.txt для последнего);
     *  - создаёт следующий процесс через fork (кроме последнего).
     *
     * Номер процесса хранится в статическом поле CURRNENT_NUMBER_PROCESS
     * (после fork у каждого процесса — своя копия, логика «номера»
     * работает за счёт последовательного fork).
     */
    class Process {
        private:
        /** @brief Текущее содержимое строки (результат чтения/редактирования). */
        std::string content;

        /** @brief Умный указатель на канал (shared_ptr — владение). */
        std::shared_ptr<Pipe> pipe;

        /** @brief Номер процесса (1..MAX_NUMBER_PROCESS). */
        int process_number;

        /** @brief PID процесса (строка, для вывода). */
        std::string pid;

        /**
         * @brief Вывести информацию о редактировании (old -> new).
         * @param oldStr Строка до редактирования.
         * @param newStr Строка после редактирования.
         * @param nameProcess Имя процесса (FirstProcess/AnotherProcess/LastProcess).
         * @note noexcept — не бросает исключений.
         */
        void printInfo(const std::string & oldStr,
                       const std::string & newStr,
                       const std::string & nameProcess) noexcept;

        /**
         * @brief Работа первого процесса: создать in.txt, прочитать,
         *        отредактировать, создать pipe, записать, создать потомка.
         */
        void workFirstProcess();

        /**
         * @brief Работа последнего процесса: прочитать из pipe,
         *        отредактировать, записать в out.txt.
         */
        void workLastProcess();

        /**
         * @brief Работа промежуточного процесса: прочитать из pipe,
         *        отредактировать, создать новый pipe, записать, создать потомка.
         */
        void workAnotherProcess();

        /**
         * @brief Создать дочерний процесс через fork(2).
         *
         * В потомке создаётся новый Process (рекурсивно), который
         * продолжает цепочку. В родителе — возврат.
         *
         * @throw ExceptionProcess Если fork(2) вернул ошибку.
         */
        void createSubProcess();

        /**
         * @brief Отредактировать один символ строки (по номеру процесса).
         * @param nameProcess Имя процесса (для вывода).
         * @note noexcept — не бросает исключений.
         */
        void editSymbol(const std::string & nameProcess) noexcept;

        /**
         * @brief Записать content в pipe (write end).
         */
        void writeInPipe();

        /**
         * @brief Прочитать из pipe (read end) в content.
         */
        void readFromPipe();

        public:
        /** @brief Максимальное количество процессов в цепочке (5). */
        static const int MAX_NUMBER_PROCESS;

        /** @brief Текущий номер процесса (1..MAX_NUMBER_PROCESS). */
        static int CURRNENT_NUMBER_PROCESS;

        /** @brief Минимальный номер процесса (1). */
        static const int MIN_NUMBER_PROCESS;

        /**
         * @brief Конструктор: выполняет работу процесса в зависимости от номера.
         * @param pipe Канал для чтения/записи (может быть nullptr для первого).
         * @throw ExceptionProcess Если номер процесса > MAX_NUMBER_PROCESS.
         */
        Process(std::shared_ptr<Pipe> pipe);

        /**
         * @brief Деструктор по умолчанию (shared_ptr сам удалит Pipe).
         * @note noexcept.
         */
        ~Process() noexcept = default;
    };

    /**
     * @class SharedFile
     * @brief Работа с файлами in.txt (вход) и out.txt (выход).
     *
     * Содержит статические методы создания входного файла, чтения
     * его содержимого и записи результата в выходной файл.
     */
    class SharedFile {
        public:
        /** @brief Имя входного файла ("in.txt"). */
        static const std::string NAME_IN_FILE;

        /** @brief Имя выходного файла ("out.txt"). */
        static const std::string NAME_OUT_FILE;

        /** @brief Начальное содержимое in.txt ("abcdf"). */
        static const std::string BEGIN_CONTENT;

        /**
         * @brief Прочитать содержимое in.txt (до 128 байт).
         * @return Строка, прочитанная из файла (ровно n байт).
         * @throw ExceptionFileWork Если open/read вернули ошибку.
         */
        static std::string getContentFromInFile();

        /**
         * @brief Записать content в out.txt (перезаписать).
         * @param content Строка для записи.
         * @throw ExceptionFileWork Если open/write вернули ошибку.
         */
        static void setContentInOutFile(const std::string & content);

        /**
         * @brief Создать in.txt с содержимым BEGIN_CONTENT.
         * @throw ExceptionFileWork Если open/write вернули ошибку.
         */
        static void createFile();
    };
}

#endif // PIPES_HPP