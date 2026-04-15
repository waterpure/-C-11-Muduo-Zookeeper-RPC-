#pragma once

#include <mprpcconfig.h>
#include "mprpcchannel.h"
#include "mprpccontroller.h"
#include "zookeeperutil.h"

//mprpc框架的基础类 负责框架的初始化操作
class MprpcApplication {
public:
    static void Init(int argc, char **argv);

    static ZkClient &GetZkClient();

    static MprpcApplication &GetInstance();

    static MprpcConfig &GetConfig();

private:
    static MprpcConfig m_config;
    static ZkClient m_zkCli;

    MprpcApplication() {
    }

    MprpcApplication(const MprpcApplication &) = delete;

    MprpcApplication(MprpcApplication &&) = delete;
};
