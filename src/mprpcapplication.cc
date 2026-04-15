#include "mprpcapplication.h"
#include <iostream>
#include <unistd.h>
#include <string>
#include <mprpcchannel.h>

MprpcConfig MprpcApplication::m_config;
ZkClient MprpcApplication::m_zkCli;

void ShowArgsHelp() {
    std::cout << "format: command -i <config>" << std::endl;
}

void MprpcApplication::Init(int argc, char **argv) {
    if (argc < 2) {
        ShowArgsHelp();
        exit(EXIT_FAILURE);
    }

    int c = 0;
    std::string config_file;
    while ((c = getopt(argc, argv, "i:")) != -1) {
        switch (c) {
            case 'i':
                config_file = optarg;
                break;
            case '?':
                std::cout << "invalid args!" << std::endl;
                ShowArgsHelp();
                exit(EXIT_FAILURE);
            case ':':
                std::cout << "need <configfile>!" << std::endl;
                ShowArgsHelp();
                exit(EXIT_FAILURE);
            default:
                break;
        }
    }
    //rpcserver_ip= rpcserver_port=

    m_config.LoadConfigFile(config_file.c_str());
    m_zkCli.Start();
    std::cout << "rpcserverip:" << m_config.Load("rpcserverip") << std::endl;
    std::cout << "rpcserverport:" << m_config.Load("rpcserverport") << std::endl;
    std::cout << "zookeeperip:" << m_config.Load("zookeeperip") << std::endl;
    std::cout << "zookeeperport:" << m_config.Load("zookeeperport") << std::endl;
}

MprpcApplication &MprpcApplication::GetInstance() {
    static MprpcApplication app;
    return app;
}

MprpcConfig &MprpcApplication::GetConfig() {
    return m_config;
}

ZkClient &MprpcApplication::GetZkClient() {
    return m_zkCli;
}



