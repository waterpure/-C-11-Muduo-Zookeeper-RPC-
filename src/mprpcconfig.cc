#include <mprpcconfig.h>
#include <iostream>
#include <string>
//框架读取配置文件类
void MprpcConfig::LoadConfigFile(const char *config_file) {
    FILE *pf = fopen(config_file, "r");
    if (nullptr == pf) {
        std::cout << "Failed to open " << config_file << std::endl;
        exit(EXIT_FAILURE);
    }
    //1.注释   2.正确的配置项   3.去掉多余空格
    while (!feof(pf)) {
        char buf[512] = {0};
        fgets(buf, 512, pf);

        std::string read_buf(buf);
        Trim(read_buf);
        if (read_buf[0] == '#' || read_buf.empty()) {
            //注释或者空行
            continue;
        }
        int idx = read_buf.find('=');


        if (idx == -1) {
            //配置项不合法
            continue;
        }

        std::string key = read_buf.substr(0, idx);
        Trim(key);
        int end_idx = read_buf.find('\n', idx);
        std::string value = read_buf.substr(idx + 1, end_idx - idx - 2);
        Trim(value);
        m_configMap.insert({key, value});
    }
}

std::string MprpcConfig::Load(const std::string &key) {
    auto it = m_configMap.find(key);
    if (it == m_configMap.end()) {
        return "";
    }
    return it->second;
}

void MprpcConfig::Trim(std::string &src_buf) {
    int idx = src_buf.find_first_not_of(' ');
    if (idx != -1) {
        src_buf = src_buf.substr(idx, src_buf.size() - idx);
    }
    //去掉后面空格
    idx = src_buf.find_last_not_of(' ');
    if (idx != -1) {
        src_buf = src_buf.substr(0, idx + 1);
    }
}

