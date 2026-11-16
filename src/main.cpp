#include "timer.hpp"

inline void printErr(const std::string & msgErr,
                     int codeErr)
{
    std::cout << msgErr << "\n" << codeErr << std::endl;
}

int main() {
    try {
        {
            timer::SecondTimer timer = timer::SecondTimer("Write");
            timer::FileWorker::writeGiBInFile();
        }
        {
            timer::SecondTimer timer = timer::SecondTimer("Read");
            timer::FileWorker::readGiBFromFile();
        }
    }
    catch (timer::ExceptionFileWork & excFW) {
        printErr(excFW.getMsgErr(),
                 excFW.getCodeErr());
    }
    catch (timer::ExceptionTimer & excTimer) {
        printErr(excTimer.getMsgErr(),
                 excTimer.getCodeErr());
    }
    return 0;
}