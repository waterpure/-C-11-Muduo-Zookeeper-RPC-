#pragma once
#include "lockqueue.h"
#include <string>

enum LogLevel {
    INFO, //  普通日志
    ERROR //  错误信息
};

class Logger {
public:
    //获取日志单例
    static Logger &GetInstance();

    //设置日志级别
    void SetLogLevel(LogLevel level);

    //写日志
    void Log(std::string msg);

private:
    int m_loglevel; //日志级别
    LockQueue<std::string> m_lckQue;

    Logger();

    Logger(const Logger &) = delete;

    Logger(Logger &&) = delete;
};

//定义宏 LOG_INFO，（"xxx %d %s",20,"xxxx"）
#define LOG_INFO(logmsgformat, ...) \
    do { \
        Logger &logger = Logger::GetInstance(); \
        logger.SetLogLevel(INFO); \
        char c[1024] = {0}; \
        /*snprintf(c, 1024, logmsgformat, ##__VA_ARGS__); \*/ \
        logger.Log(c);\
    } while( 0 )


//定义宏 LOG_ERR，（"xxx %d %s",20,"xxxx"）
#define LOG_ERR(logmsgformat, ...) \
    do { \
        Logger &logger = Logger::GetInstance(); \
        logger.SetLogLevel(ERROR); \
        char c[1024] = {0}; \
        /*snprintf(c, 1024, logmsgformat, ##__VA_ARGS__); \*/ \
        logger.Log(c);\
    } while( 0 )


