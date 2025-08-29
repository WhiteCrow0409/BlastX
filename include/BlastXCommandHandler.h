#ifndef BLASTX_COMMAND_HANDLER_H
#define BLASTX_COMMAND_HANDLER_H

#include <string>

class BlastXCommandHandler {
public:
    BlastXCommandHandler();
    std::string processCommand(const std::string &commandLine);
};

#endif