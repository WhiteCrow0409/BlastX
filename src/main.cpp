#include "../include/BlastXServer.h"
#include "../include/BlastXDatabase.h"
#include <iostream>
#include <thread>
#include <chrono>

int main(int argc, char *argv[])
{
    int port = 6379; // default
    if (argc >= 2)
        port = std::stoi(argv[1]);

    if (BlastXDatabase::getInstance().load("dump.blastx_rdb"))
        std::cout << "Database Loaded From dump.blastx_rdb\n";
    else
        std::cout << "No dump found or load failed; starting with an empty database.\n";

    BlastXServer server(port);

    // Background persistance: dump the database every 300 seconds.
    std::thread persistanceThread([]()
                                  {
                                      while (true)
                                      {
                                          std::this_thread::sleep_for(std::chrono::seconds(300));
                                          if (!BlastXDatabase::getInstance().dump("dump.blastx_rdb"))
                                              std::cerr << "Error Dumping Database\n";
                                          else
                                              std::cout << "Database Dumped to dump.blastx_rdb\n";
                                      } });
    persistanceThread.detach();

    server.run();
    return 0;
}