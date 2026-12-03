#include <seance.hpp>

namespace seance
{
    //ExceptionSeance
    ExceptionSeance::ExceptionSeance(const std::string & msgErr,
                                         const int codeErr)
                                         : msgErr(msgErr),
                                           codeErr(codeErr)
    {}
    std::string ExceptionSeance::getMsgErr() noexcept
    {
        return this->msgErr;
    }
    int ExceptionSeance::getCodeErr() noexcept
    {
        return this->codeErr;
    }
    //
    // ExceptionGroup
    ExceptionGroup::ExceptionGroup(const std::string & msgErr,
                                   const int codeErr)
                                   : ExceptionSeance(msgErr, codeErr)
    {}
    // 
    // ProcessWithSeance
    void ProcessWithSeance::createSeanse()
    {
        if (setsid() == -1) {
            throw ExceptionSeance(std::string("setsid(SEANCE)"), errno);
        }
    }
    //
    // ProcessWithGroup
    void ProcessWithGroup::createGroup() 
    {
        if (setpgid(0, 0)== -1) {
            throw ExceptionGroup(std::string("setpgid(GROUP)"), errno);
        }
    }
    //
} 

