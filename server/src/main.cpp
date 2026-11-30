#include "msg_queue.hpp"

inline void printErr(const std::string & msgErr,
                     int codeErr)
{
    std::cout << msgErr << "\n" << codeErr << std::endl;
}

int main() {
    try {
        msg_queue::Server server = msg_queue::Server();
    }
    catch (msg_queue::ExceptionFileWork & excFW) {
        printErr(excFW.getMsgErr(),
                 excFW.getCodeErr());
    }
    catch (msg_queue::ExceptionMsgQueue & excWMQ){
        printErr(excWMQ.getMsgErr(),
                 excWMQ.getCodeErr());
    }
    return 0;
}
