#include "timer.hpp"

namespace timer {
    ExceptionTimer::ExceptionTimer(const std::string & msgErr,
                                   const int codeErr)
                                    : msgErr(msgErr),
                                      codeErr(codeErr)
    {}
    std::string ExceptionTimer::getMsgErr() noexcept
    {
        return this->msgErr;
    }
    int ExceptionTimer::getCodeErr() noexcept
    {
        return this->codeErr;
    }

    ExceptionFileWork::ExceptionFileWork(const std::string & msgErr,
                                         const int codeErr)
                                        : ExceptionTimer(msgErr,codeErr)
    {}

    SecondTimer::SecondTimer(const std::string & nameTask) noexcept
                             : nameTask(nameTask)
    {
        time(&this->startTime);
    } 
    SecondTimer::~SecondTimer() noexcept
    {
        time(&this->endTime);
        std::cout << this->nameTask +
                     ":\n\t" << "worked " << std::to_string(difftime(endTime, startTime)) 
                  << std::endl;
    }
    std::string FileWorker::fileName = std::string("big_file.txt");
    std::string FileWorker::writeContent = std::string("Hello, world!\n");
    u_int32_t FileWorker::countRecord = 19173961;
    
    void FileWorker::writeGiBInFile() 
    {
        int fd = open(fileName.c_str(), O_WRONLY | O_CREAT | O_TRUNC, 0644);
        if (fd == -1) {
            throw ExceptionFileWork(std::string("open: ") + strerror(errno),
                                    errno);
        }
        for (u_int32_t i = 0; i < countRecord; ++i) {
            ssize_t n = write(fd, writeContent.data(), writeContent.size());
            if (n == -1) {
                int e = errno;
                close(fd);
                throw ExceptionFileWork(std::string("write: ") + strerror(e),
                                        e);
            }
        }

         close(fd);
    }
    void FileWorker::readGiBFromFile()
    {
        int fd = open(fileName.c_str(), O_RDONLY);
        if (fd == -1) {
            throw ExceptionFileWork(std::string("open: ") + strerror(errno),
                                    errno);
        }

        char buf[4096];
        while (true) {
            ssize_t n = read(fd, buf, sizeof(buf));
            if (n == -1) {
                int e = errno;
                close(fd);
                throw ExceptionFileWork(std::string("read: ") + strerror(e),
                                         e);
            }
            if (n == 0) break;   // EOF
        }

        close(fd);
    }
}