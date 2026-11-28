#include "pipes.hpp"

namespace pipes {
    // EXCEPTIONPIPE
    ExceptionPipe::ExceptionPipe(const std::string & msgErr,
                                   const int codeErr)
                                    : msgErr(msgErr),
                                      codeErr(codeErr)
    {}
    std::string ExceptionPipe::getMsgErr() noexcept
    {
        return this->msgErr;
    }
    int ExceptionPipe::getCodeErr() noexcept
    {
        return this->codeErr;
    }
    // EXCEPTIONFILEWORK
    ExceptionFileWork::ExceptionFileWork(const std::string & msgErr,
                                         const int codeErr)
                                        : ExceptionPipe(msgErr,codeErr)
    {}
    //
    // EXCEPTIONPROCESS
    ExceptionProcess::ExceptionProcess(const std::string & msgErr,
                                       const int codeErr)
                                       : ExceptionPipe(msgErr,codeErr)
    {}
    //
    // SHAREDFILE
    const std::string SharedFile::NAME_IN_FILE = std::string("in.txt");
    const std::string SharedFile::NAME_OUT_FILE = std::string("out.txt");
    const std::string SharedFile::BEGIN_CONTENT = "abcdf";

    void SharedFile::createFile()
    {
        int fd = open(NAME_IN_FILE.c_str(), O_WRONLY | O_CREAT | O_TRUNC, 0644);
        if (fd == -1) {
            throw ExceptionFileWork(std::string("open(write): "),
                                    errno);
        }
        if (write(fd, BEGIN_CONTENT.data(), BEGIN_CONTENT.size()) == -1) {
            close(fd);
                throw ExceptionFileWork(std::string("write: "),
                                        errno);
        }
        close(fd);
    }
    std::string SharedFile::getContentFromInFile()
    {
        //  Открыть на чтение и прочитать до 128 байт одним read
        int fd = open(NAME_IN_FILE.c_str(), O_RDONLY);
        if (fd == -1) {
            throw ExceptionFileWork(std::string("open(read): "),
                                    errno);
        }

        char charBuffer[128];
        ssize_t n = read(fd, charBuffer, 128);
        if (n == -1) {
            close(fd);
            throw ExceptionFileWork(std::string("read: "),
                                    errno);
        }

        close(fd);
        return std::string(charBuffer);
    }
    void SharedFile::setContentInOutFile(const std::string & content)
    {
        int fd = open(NAME_OUT_FILE.c_str(), O_WRONLY | O_CREAT | O_TRUNC, 0644);
        if (fd == -1) {
            throw ExceptionFileWork(std::string("open(write): "),
                                    errno);
        }
        if (write(fd, content.data(), content.size()) == -1) {
            close(fd);
            throw ExceptionFileWork(std::string("open(read): "),
                                    errno);
        }
        close(fd);
    }
    //
    // CMDWRITER
    std::mutex CmdWriter::mutex = std::mutex();
    void CmdWriter::writeInfo(const std::string & str) noexcept
    {
        std::lock_guard<std::mutex> lock(CmdWriter::mutex);
        std::cout << str << std::endl;
    }
    //
    // PROCESS
    const int Process::MAX_NUMBER_PROCESS = 5;
    int Process::CURRNENT_NUMBER_PROCESS = 1;
    const int Process::MIN_NUMBER_PROCESS = 1;
    Process::Process(std::shared_ptr<Pipe> pipe)
                    :   pipe(pipe)
    {
        // первый процесс
        if (Process::CURRNENT_NUMBER_PROCESS == 1) {
            this->workFirstProcess();
            createSubProcess();
        }
        // последний процесс
        else if (Process::CURRNENT_NUMBER_PROCESS == Process::MAX_NUMBER_PROCESS) {
            this->workLastProcess();
        }
        // промежуточный процесс
        else if (Process::CURRNENT_NUMBER_PROCESS > Process::MIN_NUMBER_PROCESS && Process::CURRNENT_NUMBER_PROCESS < Process::MAX_NUMBER_PROCESS){
            this->workAnotherProcess();
            createSubProcess();
            return;
        }
        // процесс с номером, больше максимального - ИСКЛЮЧЕНИЕ
        else {
            throw ExceptionProcess(std::string("Create process with number is more Process::MAX_NUMBER_PROCESS"),
                                   -1);
        }
    }
    
    void Process::createSubProcess() 
    {
        pid_t pid = fork();
        // подпроцесс не создан
        if (pid < 0) {
            throw ExceptionProcess(std::string("Error with create subprocess in the parent process with PID=" + std::to_string(pid)),
                                   pid);
        } 
        // дочерний процесс
        if (pid == 0) {
            Process process = Process(this->pipe);
        }
        // родительский процесс
        else {
            return;
        }
    }
    void Process::workFirstProcess() 
    {
        SharedFile::createFile();
        this->content = SharedFile::getContentFromInFile();

        this->editSymbol(std::string("FirstProcess"));

        this->pipe = std::make_shared<Pipe>();
        this->writeInPipe();
    
        Process::CURRNENT_NUMBER_PROCESS++;
        return;
    }
    void Process::workLastProcess()
    {
        this->readFromPipe();
        
        this->editSymbol(std::string("LastProcess"));

        SharedFile::setContentInOutFile(this->content);
        Process::CURRNENT_NUMBER_PROCESS++;
    }
    void Process::workAnotherProcess()
    {
        this->readFromPipe();
        this->editSymbol(std::string("AnotherProcess"));

        this->pipe = std::make_shared<Pipe>();
        this->writeInPipe();
        Process::CURRNENT_NUMBER_PROCESS++;
    }
    void Process::writeInPipe()
    {
        int fdWrite = this->pipe->getFdOnWrite();
        ssize_t n = write(fdWrite,
                          this->content.data(),
                          sizeof(*SharedFile::BEGIN_CONTENT.data()) * SharedFile::BEGIN_CONTENT.length());
        if (n == -1) {
            throw ExceptionPipe(std::string("write in pipe:"),
                                errno);
        }
    }
    void Process::readFromPipe()
    {
        char buffer[128];
        int fdRead = this->pipe->getFdOnRead();
        ssize_t n = read(fdRead, buffer, sizeof(buffer));
        if (n == -1) {
            throw ExceptionPipe(std::string("read from pipe:"),
                                errno);
        }
        this->content.assign(buffer, static_cast<size_t>(n));
    }
    void Process::editSymbol(const std::string & nameProcess) noexcept
    {
        std::string oldContent = this->content;
        std::string newContent = this->content;
        char symbol = this->content[Process::CURRNENT_NUMBER_PROCESS - 1];
        newContent[Process::CURRNENT_NUMBER_PROCESS - 1] = symbol - 32;
        this->content = newContent;
        this->printInfo(oldContent, 
                        this->content,
                        std::string(nameProcess));
    }
    void Process::printInfo(const std::string & oldStr,
                            const std::string & newStr,
                            const std::string & nameProcess) noexcept
    {
        std::string information = std::string("")+ nameProcess;
        information += std::string("|") + 
                       std::to_string(Process::CURRNENT_NUMBER_PROCESS) +
                       std::string("|");
        information += std::to_string(getpid()) +
                       std::string("|");
        information += std::string("edit:")+ 
                        oldStr + 
                        std::string("->") + 
                        newStr;
        
        CmdWriter::writeInfo(information);
        return;
    }
    //
    // PIPE
    Pipe::Pipe() noexcept
    {
        pipe(this->fd);
    }
    Pipe::~Pipe() noexcept 
    {
        this->closeFdRead();
        this->closeFdWrite();
    }
    int Pipe::getFdOnRead() noexcept
    {
        return this->fd[0];
    }
    int Pipe::getFdOnWrite() noexcept
    {
        return this->fd[1];
    }
    void Pipe::closeFdRead() noexcept
    {
        if (this->fd[0] != -1) {
            close(fd[0]);
            this->fd[0] = -1;
        }
    }
    void Pipe::closeFdWrite() noexcept
    {
        if (this->fd[0] != -1) {
            close(fd[0]);
            this->fd[0] = -1;
        }
    }
    //
};