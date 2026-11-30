#include <cstring>
#include <cerrno>
#include <string>
#include <sys/msg.h>
#include <sys/stat.h>
#include <unistd.h>
#include <iostream>

constexpr long MSG_TYPE_RESPONSE = 1;
constexpr long MSG_TYPE_REQUEST  = 2;
constexpr long MSG_TYPE_DONE     = 3;
    
struct RequestMsg {
    long mtype;          // = MSG_TYPE_REQUEST
    char path[512];      // полный путь до каталога
    long minSize;        // размер в байтах
};

struct ResponseMsg {
    long mtype;          // = MSG_TYPE_RESPONSE или MSG_TYPE_DONE
    char filename[256];
    long size;
    mode_t mode;         // права
    uid_t uid;
    gid_t gid;
};

int main(int argc, char* argv[]) {
    if (argc != 3) {
        std::cerr << "Usage: " << argv[0] << " <directory> <min_size>\n";
        return 1;
    }

    key_t key = ftok("/tmp", 'S');   // ключ
    if (key == -1) { perror("ftok"); return 1; }

    int msqid = msgget(key, 0666);  
    if (msqid == -1) { perror("msgget"); return 1; }

    // формирование запроса
    RequestMsg req;
    req.mtype = MSG_TYPE_REQUEST;
    std::strncpy(req.path, argv[1], sizeof(req.path) - 1);
    req.path[sizeof(req.path) - 1] = '\0';
    req.minSize = std::atol(argv[2]);

    // запрос
    if (msgsnd(msqid, &req, sizeof(req) - sizeof(long), 0) == -1) {
        perror("msgsnd"); return 1;
    }

    // четение ответов, пока не MSG_TYPE_DONE 
    ResponseMsg resp;
    while (true) {
        if (msgrcv(msqid, &resp, sizeof(resp) - sizeof(long), 0, 0) == -1) {
            perror("msgrcv"); break;
        }

        if (resp.mtype == MSG_TYPE_DONE) break;

        if (resp.mtype == MSG_TYPE_RESPONSE) {
            std::cout << "File: " << resp.filename
                      << " | Size: " << resp.size
                      << " | Mode: " << std::oct << resp.mode << std::dec
                      << " | UID: " << resp.uid
                      << " | GID: " << resp.gid << "\n";
        }
    }
    msgctl(msqid, IPC_RMID, nullptr);
    return 0;
}