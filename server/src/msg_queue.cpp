#include <msg_queue.hpp>

namespace msg_queue {
    //ExceptionMsgQueue
    ExceptionMsgQueue::ExceptionMsgQueue(const std::string & msgErr,
                                         const int codeErr)
                                         : msgErr(msgErr),
                                           codeErr(codeErr)
    {}
    std::string ExceptionMsgQueue::getMsgErr() noexcept
    {
        return this->msgErr;
    }
    int ExceptionMsgQueue::getCodeErr() noexcept
    {
        return this->codeErr;
    }
    //

    ExceptionFileWork::ExceptionFileWork(const std::string & msgErr,
                                         const int codeErr)
                                        : ExceptionMsgQueue(msgErr,codeErr)
    {}

    FileInformation::FileInformation(const char filename[256],
                                     long size,
                                     mode_t mode,
                                     uid_t uid,
                                     gid_t gid) 
    {
        std::strncpy(this->fname, filename, sizeof(this->fname) - 1);
        this->size = size;
        this->gid = gid;
        this->uid = uid;
        this->mode = mode;
    }
    ResponseMsg FileInformation::makeResponse()
    {
        struct ResponseMsg response;
        std::strncpy(response.filename, this->fname, sizeof(response.filename) - 1);
        response.mtype = MSG_TYPE_RESPONSE;
        response.size = this->size;
        response.mode = this->mode;
        response.uid = this->uid;
        response.gid = this->gid;
        return response;
    }

    FileInformation * DirAnalyzer::getInformationAboutFile(const std::string & fileName,
                                                           const std::string & dirName,
                                                           const long targetSize)
    {
        std::string fullPathFile = dirName + "/" + fileName;

        struct stat st;
        if (stat(fullPathFile.c_str(), &st) == -1) {
            return nullptr;
        }
        long size = static_cast<long>(st.st_size);
        if (size > targetSize) {

            return new FileInformation(fileName.data(),
                                       size,
                                       st.st_mode,
                                       st.st_uid,
                                       st.st_gid);
        }
        return nullptr;
    }
    std::list<FileInformation *> DirAnalyzer::getFilesInDirBySize(const std::string & targetDir,
                                                                  const long targetSize)
    {
        std::list<FileInformation *> listFiles = std::list<FileInformation *>();
        DIR * dir = opendir(targetDir.data());
        FileInformation * tempPtr = nullptr;

        if (dir == NULL) {
            throw ExceptionFileWork(std::string("DirAnalyzer::getFilesInDirBySize()") + std::string(strerror(errno)),
                                    errno);
        }
        struct dirent *entry;

        while(1) {
            errno = 0;
            entry = readdir(dir);

            // окончание чтения директории
            if (entry == NULL) {
                if (errno != 0) {
                    throw ExceptionFileWork(std::string("DirAnalyzer::getFilesInDirBySize()") + std::string(strerror(errno)),
                                      errno);
                }
                closedir(dir);
                break;
            }
            std::string filename = std::string(entry->d_name);

            tempPtr = DirAnalyzer::getInformationAboutFile(filename,
                                                           targetDir,
                                                           targetSize);
            if (tempPtr != nullptr) {
                listFiles.push_back(tempPtr);
            }
        }
        return listFiles;
    }

    void DirAnalyzer::deleteMemmory(std::list<FileInformation *> & listFiles) noexcept
    {
        for (auto iter = listFiles.begin(); iter != listFiles.end(); iter++) {
            delete *iter;
        }
        listFiles.clear();
    }

    Server::Server() {
        // ключ
        key_t key = ftok("/tmp", 'S');   // '.' — текущий каталог, 'S' — proj_id
        if (key == -1) {
            throw ExceptionMsgQueue(std::string("ftok"), errno);
        }
        // создание очереди
        int msqid = msgget(key, IPC_CREAT | 0666);
        if (msqid == -1) {
            throw ExceptionMsgQueue(std::string("msgget"), errno);
        }
        // блокирующий msgrcv, тип MSG_TYPE_REQUEST
        RequestMsg request;
        if (msgrcv(msqid, &request, sizeof(request) - sizeof(long), MSG_TYPE_REQUEST, 0) == -1) {
            throw ExceptionMsgQueue(std::string("msgrcv"), errno);
        }

        std::list<FileInformation *> files = DirAnalyzer::getFilesInDirBySize(request.path, request.minSize);
        
        for (auto iter = files.begin(); iter != files.end(); iter++) {
            FileInformation finfo = **iter;
            ResponseMsg response = finfo.makeResponse();

            if (msgsnd(msqid, &response, sizeof(response) - sizeof(long), 0) == -1) {
                throw ExceptionMsgQueue(std::string("msgsnd"), -1);
            }
        }
        // посылание сообщения о конце
        ResponseMsg done;
        done.mtype = MSG_TYPE_DONE;
        done.filename[0] = '\0';
        if (msgsnd(msqid, &done, sizeof(done) - sizeof(long), 0) == -1) {
            throw ExceptionMsgQueue(std::string("msgsnd"), -1);
        }

        DirAnalyzer::deleteMemmory(files);
    }
} 