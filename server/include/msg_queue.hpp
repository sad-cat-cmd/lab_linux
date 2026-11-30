/**
 * @file msg_queue.hpp
 * @brief Утилиты для работы с очередью сообщений System V:
 *        сервер, обход каталога, информация о файлах.
 *
 * Заголовочный файл объявляет namespace msg_queue, содержащий:
 *  - классы исключений ExceptionMsgQueue (базовый), ExceptionFileWork;
 *  - константы типов сообщений (REQUEST, RESPONSE, DONE);
 *  - структуры сообщений RequestMsg, ResponseMsg;
 *  - FileInformation — информация об одном файле;
 *  - DirAnalyzer — обход каталога и фильтрация по размеру;
 *  - Server — серверная логика (msgget, msgrcv, msgsnd).
 *
 * Используются функции:
 * ftok(3), msgget(2), msgrcv(2), msgsnd(2), msgctl(2),
 * opendir(3), readdir(3), closedir(3), stat(2).
 */

#ifndef MSG_QUEUE_HPP
#define MSG_QUEUE_HPP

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

/**
 * @namespace msg_queue
 * @brief Пространство имён для работы с очередью сообщений и файлами.
 */
namespace msg_queue {

    /**
     * @class ExceptionMsgQueue
     * @brief Базовое исключение для ошибок работы с очередью сообщений.
     *
     * Наследуется от std::exception. Хранит текстовое сообщение об ошибке
     * и код ошибки (значение errno на момент возникновения исключения).
     */
    class ExceptionMsgQueue : public std::exception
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
        ExceptionMsgQueue(const std::string & msgErr,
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
     * @brief Исключение для ошибок файловых операций (opendir/readdir/stat).
     *
     * Наследуется от ExceptionMsgQueue, переиспользует поля msgErr и codeErr.
     */
    class ExceptionFileWork : public ExceptionMsgQueue {
        public:
        /**
         * @brief Конструктор исключения файловых операций.
         * @param msgErr Текстовое описание ошибки.
         * @param codeErr Код ошибки (обычно errno).
         */
        ExceptionFileWork(const std::string & msgErr,
                          const int codeErr);
    };

    /** @brief Тип сообщения: ответ с информацией о файле (сервер → клиент). */
    constexpr long MSG_TYPE_RESPONSE = 1;

    /** @brief Тип сообщения: запрос (клиент → сервер). */
    constexpr long MSG_TYPE_REQUEST  = 2;

    /** @brief Тип сообщения: маркер окончания ответа (сервер → клиент). */
    constexpr long MSG_TYPE_DONE     = 3;

    /**
     * @struct RequestMsg
     * @brief Сообщение-запрос от клиента к серверу.
     *
     * Содержит путь до каталога и минимальный размер файла.
     * Поле mtype обязательно первым (long, ≠ 0).
     */
    struct RequestMsg {
        /** @brief Тип сообщения = MSG_TYPE_REQUEST. */
        long mtype;

        /** @brief Полный путь до каталога для обхода. */
        char path[512];

        /** @brief Минимальный размер файла в байтах (файлы больше — подходят). */
        long minSize;
    };

    /**
     * @struct ResponseMsg
     * @brief Сообщение-ответ с информацией об одном файле (или DONE).
     *
     * Поле mtype обязательно первым (long, ≠ 0). Для DONE — filename[0] = '\0',
     * остальные поля не используются.
     */
    struct ResponseMsg {
        /** @brief Тип сообщения = MSG_TYPE_RESPONSE или MSG_TYPE_DONE. */
        long mtype;

        /** @brief Имя файла (без пути). */
        char filename[256];

        /** @brief Размер файла в байтах. */
        long size;

        /** @brief Права доступа (st_mode). */
        mode_t mode;

        /** @brief UID владельца. */
        uid_t uid;

        /** @brief GID группы. */
        gid_t gid;
    };

    /**
     * @class FileInformation
     * @brief Информация об одном файле (имя, размер, права, владелец, группа).
     *
     * Хранит данные, полученные из stat(2), и умеет формировать ResponseMsg
     * для отправки через очередь сообщений.
     */
    class FileInformation {
        private:
        /** @brief Имя файла (без пути). */
        char fname[256];

        /** @brief Размер файла в байтах. */
        long size;

        /** @brief Права доступа (st_mode). */
        mode_t mode;

        /** @brief UID владельца. */
        uid_t uid;

        /** @brief GID группы. */
        gid_t gid;

        public:
        /**
         * @brief Конструктор: сохраняет информацию о файле.
         * @param filename Имя файла (копируется через strncpy).
         * @param size Размер в байтах.
         * @param mode Права доступа.
         * @param uid UID владельца.
         * @param gid GID группы.
         */
        FileInformation(const char filename[256],
                        long size,
                        mode_t mode,
                        uid_t uid,
                        gid_t gid);

        /**
         * @brief Сформировать ResponseMsg для отправки через очередь.
         * @return Структура ResponseMsg с mtype = MSG_TYPE_RESPONSE
         *         и заполненными полями (filename, size, mode, uid, gid).
         */
        ResponseMsg makeResponse();
    };

    /**
     * @class DirAnalyzer
     * @brief Обход каталога и фильтрация файлов по размеру.
     *
     * Все методы статические. getFilesInDirBySize обходит каталог,
     * для каждого файла вызывает getInformationAboutFile (stat + фильтр
     * по размеру), возвращает список FileInformation* (владелец — вызывающий,
     * освобождать через deleteMemmory).
     */
    class DirAnalyzer {
        private:
        /**
         * @brief Получить информацию о файле, если его размер > targetSize.
         * @param fileName Имя файла (без пути).
         * @param dirName Каталог, где находится файл.
         * @param targetSize Минимальный размер (файлы больше — подходят).
         * @return Указатель на FileInformation (new) или nullptr, если
         *         stat(2) упал или размер ≤ targetSize.
         */
        static FileInformation * getInformationAboutFile(const std::string & fileName,
                                                         const std::string & dirName,
                                                         const long targetSize);
        public:
        /**
         * @brief Освободить память списка FileInformation* (delete + clear).
         * @param listFiles Список указателей (по ссылке — после вызова пуст).
         * @note noexcept — не бросает исключений.
         */
        static void deleteMemmory(std::list<FileInformation *> & listFiles) noexcept;

        /**
         * @brief Обойти каталог и вернуть список файлов размером > targetSize.
         * @param targetDir Путь до каталога.
         * @param targetSize Минимальный размер (файлы больше — подходят).
         * @return Список FileInformation* (владелец — вызывающий).
         * @throw ExceptionFileWork Если opendir(3) или readdir(3) вернули ошибку.
         */
        static std::list<FileInformation *> getFilesInDirBySize(const std::string & targetDir,
                                                                const long targetSize);
    };

    /**
     * @class Server
     * @brief Серверная логика: создание очереди, приём запроса, отправка ответов.
     *
     * В конструкторе:
     *  - ftok("/tmp", 'S') — ключ;
     *  - msgget(key, IPC_CREAT | 0666) — создание/подключение очереди;
     *  - msgrcv(MSG_TYPE_REQUEST) — блокирующее ожидание запроса;
     *  - getFilesInDirBySize — обход каталога;
     *  - msgsnd(ResponseMsg) для каждого файла;
     *  - msgsnd(DONE) — маркер окончания;
     *  - deleteMemmory — очистка списка.
     *
     * @throw ExceptionMsgQueue При ошибках ftok/msgget/msgrcv/msgsnd.
     * @throw ExceptionFileWork При ошибках обхода каталога.
     */
    class Server {
        private:

        public:
        /**
         * @brief Конструктор: выполняет всю серверную логику (см. описание класса).
         */
        Server();
    };
}

#endif // MSG_QUEUE_HPP