#ifndef BLASTX_SERVER_H
#define BLASTX_SERVER_H

#include <string>
#include <atomic>

class BlastXServer
{
public:
    BlastXServer(int port);
    void run();
    void shutdown();

private:
    int port;
    int server_socket;
    std::atomic<bool> running;

    void setupSignalHandler();
};

#endif