#include <linker/os/windows/syscalls.hpp>

namespace vysionc
{
    namespace linker
    {
        namespace windows
        {
            // Only mappings whose argument list matches the Win32 signature exactly are listed.
            // Anything else is rejected at link time instead of guessing the meaning.
            bool Resolve_Call(opcodes op, SystemCall& out)
            {
                switch (op)
                {
                    case opcodes::exit:
                        out = SystemCall{"kernel32.dll", "ExitProcess", 1};
                        return true;

                    case opcodes::sys_process_getpid:
                        out = SystemCall{"kernel32.dll", "GetCurrentProcessId", 0};
                        return true;

                    case opcodes::sys_process_gettid:
                        out = SystemCall{"kernel32.dll", "GetCurrentThreadId", 0};
                        return true;

                    case opcodes::sys_virtual_alloc:
                        out = SystemCall{"kernel32.dll", "VirtualAlloc", 4};
                        return true;

                    case opcodes::sys_virtual_free:
                        out = SystemCall{"kernel32.dll", "VirtualFree", 3};
                        return true;

                    case opcodes::sys_virtual_protect:
                        out = SystemCall{"kernel32.dll", "VirtualProtect", 4};
                        return true;

                    case opcodes::sys_virtual_query:
                        out = SystemCall{"kernel32.dll", "VirtualQuery", 3};
                        return true;

                    case opcodes::sys_virtual_lock:
                        out = SystemCall{"kernel32.dll", "VirtualLock", 2};
                        return true;

                    case opcodes::sys_virtual_unlock:
                        out = SystemCall{"kernel32.dll", "VirtualUnlock", 2};
                        return true;

                    case opcodes::sys_debug_break:
                        out = SystemCall{"kernel32.dll", "DebugBreak", 0};
                        return true;

                    case opcodes::sys_output:
                        out = SystemCall{"msvcrt.dll", "_write", 3};
                        return true;

                    case opcodes::module_load:
                        out = SystemCall{"kernel32.dll", "LoadLibraryA", 1};
                        return true;

                    case opcodes::module_has:
                    case opcodes::module_getproc:
                        out = SystemCall{"kernel32.dll", "GetProcAddress", 2};
                        return true;

                    default:
                        return false;
                }
            }
        }
    }
}
