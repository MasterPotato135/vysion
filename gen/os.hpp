#ifndef OS_HPP
#define OS_HPP

#ifdef _WIN32
    #define VYSION_OS_WIN
    #define VYSION_ALLOW_IFSTREAM

#elif defined(__linux__)
    #define VYSION_OS_LINUX
    #define VYSION_ALLOW_IFSTREAM

#elif defined(__APPLE__)
    #include <TargetConditionals.h>

    #ifdef TARGET_OS_MAC
        #define VYSION_OS_MACOS
    #endif

    #define VYSION_ALLOW_IFSTREAM

#elif defined(__FreeBSD__)
    #define VYSION_OS_FREEBSD
    #define VYSION_ALLOW_IFSTREAM

#elif defined(__unix__)
    #define VYSION_OS_UNIX
    #define VYSION_ALLOW_IFSTREAM

#endif

#endif