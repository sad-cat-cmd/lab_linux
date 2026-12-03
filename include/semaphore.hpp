/**
 * @file semaphore.hpp
 * @brief Утилиты для работы с разделяемой памятью и семафорами System V.
 *
 * Заголовочный файл объявляет namespace semaphore, содержащий:
 *  - классы исключений ExceptionSemaphore (базовый), ExceptionSharedMemory;
 *  - структуру SharedData (строка + позиция + флаги);
 *  - SharedMemory — обёртка над shmget/shmat;
 *  - Semaphore — обёртка над semget/semop (P/V);
 *  - Worker — обработка строки в разделяемой памяти;
 *  - CmdWriter — потокобезопасный вывод.
 *
 * Используются функции:
 * ftok(3), shmget(2), shmat(2), shmdt(2), shmctl(2),
 * semget(2), semctl(2), semop(2).
 */

#ifndef SEMAPHORE_HPP
#define SEMAPHORE_HPP

#include <iostream>
#include <list>
#include <dirent.h>
#include <sys/stat.h>
#include <pwd.h>
#include <cstring>
#include <cerrno>
#include <string>
#include <sys/msg.h>
#include <sys/stat.h>
#include <unistd.h>
#include <pthread.h>
#include <semaphore.h>
#include <sys/sem.h>
#include <mutex>
#include <thread>
#include <sys/shm.h>
#include <sys/ipc.h>
#include <sys/types.h>
#include <sys/wait.h>

/**
 * @namespace semaphore
 * @brief Пространство имён для работы с семафорами и разделяемой памятью.
 */
namespace semaphore {

    /**
     * @class ExceptionSemaphore
     * @brief Базовое исключение для ошибок работы с семафорами.
     *
     * Наследуется от std::exception. Хранит текстовое сообщение об ошибке
     * и код ошибки (значение errno на момент возникновения исключения).
     */
    class ExceptionSemaphore : public std::exception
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
        ExceptionSemaphore(const std::string & msgErr,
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
     * @class ExceptionSharedMemory
     * @brief Исключение для ошибок работы с разделяемой памятью.
     *
     * Наследуется от ExceptionSemaphore, переиспользует поля msgErr и codeErr.
     */
    class ExceptionSharedMemory : public ExceptionSemaphore {
        public:
        /**
         * @brief Конструктор исключения разделяемой памяти.
         * @param msgErr Текстовое описание ошибки.
         * @param codeErr Код ошибки (обычно errno).
         */
        ExceptionSharedMemory(const std::string & msgErr,
                              const int codeErr);
    };

    /**
     * @struct SharedData
     * @brief Данные, разделяемые между процессами.
     *
     * Хранится в разделяемой памяти (shmget/shmat). Содержит строку,
     * текущую позицию обработки, длину и флаг завершения.
     */
    struct SharedData {
        /** @brief Строка для обработки (до 255 символов + '\0'). */
        char text[256];

        /** @brief Текущий обрабатываемый символ (индекс в text). */
        int  pos;

        /** @brief Длина строки (strlen(text)). */
        int  len;

        /** @brief Флаг: 1 — обработка завершена, 0 — нет. */
        int  done;
    };

    /**
     * @class SharedMemory
     * @brief Обёртка над разделяемой памятью System V (shmget/shmat).
     *
     * В конструкторе создаёт сегмент (IPC_CREAT | 0666), присоединяет
     * (shmat) и копирует строку в shm->text. Указатель на SharedData
     * доступен через getSharedData().
     *
     * @note Деструктор должен вызывать shmdt + shmctl(IPC_RMID)
     *       (в текущей версии — не реализован, утечка сегмента).
     */
    class SharedMemory {
        private:
        /** @brief Указатель на разделяемую память (shmat). */
        SharedData * shm = nullptr;

        public:
        /**
         * @brief Конструктор: создать сегмент, присоединить, записать строку.
         * @param sharedString Строка для записи в разделяемую память.
         * @throw ExceptionSharedMemory Если shmget/shmat вернули ошибку.
         */
        SharedMemory(const std::string & sharedString);

        /**
         * @brief Получить указатель на разделяемые данные.
         * @return Указатель SharedData* (валиден до shmdt).
         * @note noexcept — не бросает исключений.
         */
        SharedData * getSharedData() noexcept;

        /**
         * @brief Вывести текущее состояние разделяемой памяти в std::cout.
         * @note noexcept — не бросает исключений.
         */
        void printState() noexcept;
    };

    /**
     * @class Semaphore
     * @brief Обёртка над семафором System V (semget/semop).
     *
     * В конструкторе создаёт набор из 1 семафора (IPC_PRIVATE),
     * инициализирует значением 1 (SETVAL), настраивает sembuf
     * для P (waiting, -1) и V (realesing, +1).
     *
     * @note Деструктор должен вызывать semctl(IPC_RMID)
     *       (в текущей версии — не реализован, утечка набора).
     */
    class Semaphore {
        private:
        /** @brief ID набора семафоров (semget). */
        int semId;

        /** @brief Операция P: sem_op = -1 (wait). */
        struct sembuf waiting;

        /** @brief Операция V: sem_op = +1 (signal). */
        struct sembuf realesing;

        public:
        /**
         * @brief P: уменьшить семафор (если 0 — блокироваться).
         * @throw ExceptionSemaphore Если semop вернул ошибку.
         */
        void wait();

        /**
         * @brief V: увеличить семафор (разбудить ожидающих).
         * @throw ExceptionSemaphore Если semop вернул ошибку.
         */
        void realese();

        /**
         * @brief Конструктор: создать семафор, SETVAL=1, настроить sembuf.
         * @throw ExceptionSemaphore Если semget/semctl вернули ошибку.
         */
        Semaphore();
    };

    /**
     * @class Worker
     * @brief Обработка строки в разделяемой памяти (один шаг).
     *
     * workSharedMemory: P(sem) → если done — V(sem) и return -1;
     * иначе заменить один символ (tolower), pos++, если pos >= len —
     * done=1, V(sem), return 0.
     */
    class Worker {
        private:
        /**
         * @brief Вывести информацию об изменении строки.
         * @param oldStr Строка до изменения.
         * @param newStr Строка после изменения.
         * @note noexcept.
         */
        static void printInfo(const std::string & oldStr,
                              const std::string & newStr) noexcept;

        public:
        /**
         * @brief Один шаг обработки: P → изменить символ → V.
         * @param shared Разделяемая память (SharedData).
         * @param sem Семафор для синхронизации.
         * @return 0 — шаг выполнен, -1 — обработка завершена (done).
         * @note noexcept — не бросает исключений.
         */
        static int workSharedMemory(SharedMemory & shared,
                                    Semaphore & sem) noexcept;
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
}

#endif // SEMAPHORE_HPP