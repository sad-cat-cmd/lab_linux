#include <semaphore.hpp>

namespace semaphore
{
    //ExceptionMsgQueue
    ExceptionSemaphore::ExceptionSemaphore(const std::string & msgErr,
                                         const int codeErr)
                                         : msgErr(msgErr),
                                           codeErr(codeErr)
    {}
    std::string ExceptionSemaphore::getMsgErr() noexcept
    {
        return this->msgErr;
    }
    int ExceptionSemaphore::getCodeErr() noexcept
    {
        return this->codeErr;
    }
    //
    // ExceptionSharedMemory
    ExceptionSharedMemory::ExceptionSharedMemory(const std::string & msgErr,
                                                 const int codeErr) 
                                                 : ExceptionSemaphore(msgErr, codeErr)
    {}
    //
    // Semaphore
    Semaphore::Semaphore()
    {
        this->semId = semget(IPC_PRIVATE, 1, IPC_CREAT | 0666);
        if (this->semId == -1){
            throw new ExceptionSemaphore(std::string("semget"),
                                         errno);
        }
        union semun { int val; } arg; 
        arg.val = 1; 
        if (semctl(semId, 0, SETVAL, arg) == -1) 
        {
            throw new ExceptionSemaphore(std::string("semctl"),
                                         errno);
        }
        this->waiting.sem_num = 0;
        this->waiting.sem_op  = -1;
        this->waiting.sem_flg = 0;

        this->realesing.sem_num = 0;
        this->realesing.sem_op  = 1;
        this->realesing.sem_flg = 0;
    }
    void Semaphore::wait() {
        if (semop(this->semId, & this->waiting, 1) == -1) {
            throw new ExceptionSemaphore(std::string("semop(wait)"),
                                         errno);
        }
    }
    void Semaphore::realese() {
        if (semop(this->semId, &this->realesing, 1) == -1) {
            throw new ExceptionSemaphore(std::string("semop(realise)"),
                                         errno);
        }
    }
    //
    // CmdWriter
    std::mutex CmdWriter::mutex = std::mutex();
    void CmdWriter::writeInfo(const std::string & str) noexcept
    {
        std::lock_guard<std::mutex> lock(CmdWriter::mutex);
        std::cout << str << std::endl;
    }
    //
    // SharedMemory
    SharedMemory::SharedMemory(const std::string & sharedString)
    {
        key_t key = ftok("/tmp", 'M');
        int shmid = shmget(key, sizeof(SharedData), IPC_CREAT | 0666);  // создать
        if (shmid == -1) { 
            throw new ExceptionSharedMemory(std::string("shmget(sharedMemory)"),
                                            errno);
        }
        // присоединение на адрессное пространство процесса
        this->shm = (SharedData*)shmat(shmid, nullptr, 0);

        if (this->shm == (void*)-1) {
            throw new ExceptionSharedMemory(std::string("shmat(sharedMemory)"),
                                            errno);
        }
        // запись данных в разделяемую память
        std::strncpy(this->shm->text, sharedString.c_str(), sizeof(this->shm->text) - 1);
        this->shm->text[sizeof(this->shm->text) - 1] = '\0';
        this->shm->len  = (int)std::strlen(this->shm->text);
        this->shm->pos  = 0;
        this->shm->done = 0;
    }
    SharedData * SharedMemory::getSharedData() noexcept
    {
        return this->shm;
    }
    void SharedMemory::printState() noexcept
    {
        std::cout << std::string("state of shared memory:\n") 
                  << std::string("Text:") + std::string(this->shm->text) + std::string("\n")
                  << std::string("Length:") + std::to_string(this->shm->len) + std::string("\n")
                  << std::string("Position:") + std::to_string(this->shm->pos) + std::string("\n")\
                  << std::string("Done:") + std::to_string(this->shm->done) << std::endl ;
    }
    // Worker
    int Worker::workSharedMemory(SharedMemory & shared,
                                 Semaphore & sem) noexcept
    {
        sem.wait();
        SharedData * data = shared.getSharedData();
        if (data->done == 1) {
            sem.realese();
            return -1;
        }
        std::string old = std::string(data->text);
        std::string str = std::string(data->text);
        char oldSym = str[data->pos];
        oldSym += 32;
        str[data->pos] = oldSym;

        std::strncpy(data->text, str.c_str(), sizeof(data->text) - 1);
        data->pos += 1;
        if (data->pos >= data->len) {
            data->done = 1;
        }
        
        Worker::printInfo(old,
                          str);
                          
        sem.realese();
        return 0;
    }
    void Worker::printInfo(const std::string & oldStr,
                           const std::string & newStr) noexcept
    {
        std::string information = std::to_string(getpid()) + std::string("|");
        information += "edit:" + oldStr;
        information += "->" + newStr;
        CmdWriter::writeInfo(information);
    }
    // Worker
}  
