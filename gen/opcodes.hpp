
#ifndef OPCODES_HPP
#define OPCODES_HPP

#include <cstdint>

enum class opcodes : uint16_t
{
    // ========================================
    // ARITHMETIC OPERATIONS
    // ========================================

    addix,
    addx,
    subix,
    subx,
    multix,
    multx,
    divix,
    divx,
    modix,
    modx,
    neg,
    abs,
    inc,
    dec,
    inci,
    deci,
    min,
    max,
    mulhi,
    divmod,

    // ========================================
    // BITWISE OPERATIONS
    // ========================================

    andix,
    andx,
    orix,
    orx,
    xorix,
    xorx,
    not_,
    shlix,
    shlx,
    shrix,
    shrx,
    sarix,
    sarx,
    rolix,
    rolx,
    rorix,
    rorx,
    bswap,
    clz,
    ctz,
    popcnt,
    bittest,
    bitset,
    bitclear,
    bitflip,

    // ========================================
    // REGISTER OPERATIONS
    // ========================================

    mov,
    movi,
    swap,
    clr,
    copy,
    lea,
    select,

    // ========================================
    // COMPARISON OPERATIONS
    // ========================================

    cmpix,
    cmpx,
    cmpeq,
    cmpne,
    cmplt,
    cmple,
    cmpgt,
    cmpge,
    test,
    testi,

    // ========================================
    // CONDITIONAL CALLS
    // ========================================

    call,
    calle,
    callne,
    calll,
    callle,
    callg,
    callge,
    callz,
    callnz,
    callc,
    callnc,
    callo,
    callno,
    calls,
    callns,
    // [bytegen] desvios sem retorno (if/while/for); as regras só definem call condicional
    jmp,
    jz,
    jnz,

    // ========================================
    // MEMORY OPERATIONS
    // ========================================

    ld,
    ldi,
    ldr,
    ld64,
    ld32,
    ld16,
    ld8,
    ldsx,
    ldzx,
    wr,
    wri,
    wrr,
    wr64,
    wr32,
    wr16,
    wr8,
    memcpy,
    memset,
    memcmp,
    alloc,
    realloc,
    free,

    // ========================================
    // ARRAY OPERATIONS
    // ========================================

    newarr,
    delarr,
    arrlen,
    arrget,
    arrset,
    arrcopy,
    arrresize,
    arrtype,

    // ========================================
    // ITERATOR OPERATIONS
    // ========================================

    iter_create,
    iter_next,
    iter_value,
    iter_end,
    iter_free,

    // ========================================
    // FUNCTION POINTER OPERATIONS
    // ========================================

    callr,
    callri,
    fnptr,
    fnnull,
    fncompare,

    // ========================================
    // STACK OPERATIONS
    // ========================================

    push,
    pop,
    pushi,
    get,
    peek,
    drop,
    dup,
    swapstack,
    stacksize,
    stackalloc,
    stackfree,

    // ========================================
    // FUNCTION OPERATIONS
    // ========================================

    ret,
    reti,
    retr,
    arg,
    argi,
    enter,
    leave,
    local,
    locals,
    loadlocal,
    storelocal,

    // ========================================
    // TYPE CONVERSION
    // ========================================

    cast,
    zext,
    sext,
    trunc,
    itof,
    ftoi,
    reinterpret,

    // ========================================
    // FLOATING POINT OPERATIONS
    // ========================================

    fadd,
    fsub,
    fmul,
    fdiv,
    fneg,
    fabs,
    fsqrt,
    fmin,
    fmax,
    fcmp,
    fround,
    ffloor,
    fceil,
    ftrunc,

    // ========================================
    // STRING OPERATIONS
    // ========================================

    strnew,
    strfree,
    strcpy,
    strcat,
    strcmp,
    strlen,
    strget,
    strset,

    // ========================================
    // OBJECT OPERATIONS
    // ========================================

    newobj,
    delobj,
    getfield,
    setfield,
    getstatic,
    setstatic,
    vcall,
    instanceof,
    checkcast,

    // ========================================
    // ASYNC OPERATIONS
    // ========================================

    task_create,
    task_start,
    await,
    awaitall,
    awaitany,
    task_status,
    task_cancel,
    async_ret,
    async,

    // ========================================
    // ATOMIC OPERATIONS
    // ========================================

    atomic_load,
    atomic_store,
    atomic_add,
    atomic_sub,
    atomic_exchange,
    cas,

    // ========================================
    // SYSTEM OPERATIONS
    // ========================================

    nop,
    halt,
    exit,
    syscall,
    trap,
    debug,
    breakpoint,

    // ========================================
    // THREAD OPERATIONS
    // ========================================

    thread_create,
    thread_join,
    thread_exit,
    mutex_lock,
    mutex_unlock,

    // ========================================
    // CONTROL OPERATIONS
    // ========================================

    bounds,
    chkstk,
    switch_,
    case_,
    default_,

    // ========================================
    // SYSCALLS - CONSOLE / IO
    // ========================================

    sys_getcursor,
    sys_getvc,
    sys_outcolor,
    sys_input,
    sys_delvout,
    sys_replaceout,
    sys_output,

    // ========================================
    // SYSCALLS - PROCESS MANAGEMENT
    // ========================================

    sys_process_getpid,
    sys_process_getppid,
    sys_process_gettid,
    sys_process_create,
    sys_process_open,
    sys_process_close,
    sys_process_kill,
    sys_process_suspend,
    sys_process_resume,
    sys_process_wait,
    sys_process_status,
    sys_process_exitcode,
    sys_process_getinfo,
    sys_process_setpriority,
    sys_process_getpriority,
    sys_process_enum,
    sys_process_parent,

    // ========================================
    // SYSCALLS - THREAD MANAGEMENT
    // ========================================

    sys_thread_create,
    sys_thread_open,
    sys_thread_close,
    sys_thread_join,
    sys_thread_detach,
    sys_thread_suspend,
    sys_thread_resume,
    sys_thread_kill,
    sys_thread_getpriority,
    sys_thread_setpriority,
    sys_thread_affinity,
    sys_thread_getinfo,
    sys_thread_enum,

    // ========================================
    // SYSCALLS - MEMORY MANAGEMENT
    // ========================================

    sys_virtual_alloc,
    sys_virtual_free,
    sys_virtual_protect,
    sys_virtual_query,
    sys_virtual_lock,
    sys_virtual_unlock,
    sys_physical_alloc,
    sys_physical_free,
    sys_memory_map,
    sys_memory_unmap,
    sys_memory_copy,
    sys_memory_zero,
    sys_memory_getinfo,
    sys_memory_getregions,

    // ========================================
    // SYSCALLS - FILE SYSTEM
    // ========================================

    sys_file_create,
    sys_file_open,
    sys_file_close,
    sys_file_read,
    sys_file_write,
    sys_file_flush,
    sys_file_seek,
    sys_file_tell,
    sys_file_size,
    sys_file_resize,
    sys_file_delete,
    sys_file_rename,
    sys_file_copy,
    sys_file_move,
    sys_file_exists,
    sys_file_getinfo,
    sys_file_setattr,
    sys_file_lock,
    sys_file_unlock,
    sys_file_watch,
    sys_file_unwatch,

    // ========================================
    // SYSCALLS - DIRECTORY MANAGEMENT
    // ========================================

    sys_dir_create,
    sys_dir_delete,
    sys_dir_open,
    sys_dir_close,
    sys_dir_read,
    sys_dir_rewind,
    sys_dir_exists,
    sys_dir_rename,
    sys_dir_getcurrent,
    sys_dir_setcurrent,
    sys_dir_getparent,
    sys_dir_getinfo,

    // ========================================
    // SYSCALLS - STORAGE DEVICES
    // ========================================

    sys_disk_enum,
    sys_disk_open,
    sys_disk_close,
    sys_disk_read,
    sys_disk_write,
    sys_disk_flush,
    sys_disk_getinfo,
    sys_disk_getsize,
    sys_disk_getsector,
    sys_volume_enum,
    sys_volume_open,
    sys_volume_close,
    sys_volume_mount,
    sys_volume_unmount,
    sys_volume_getinfo,

    // ========================================
    // SYSCALLS - DEVICE MANAGEMENT
    // ========================================

    sys_device_enum,
    sys_device_open,
    sys_device_close,
    sys_device_read,
    sys_device_write,
    sys_device_ioctl,
    sys_device_getinfo,
    sys_device_getstate,
    sys_device_enable,
    sys_device_disable,
    sys_device_watch,

    // ========================================
    // SYSCALLS - DRIVER MANAGEMENT
    // ========================================

    sys_driver_load,
    sys_driver_unload,
    sys_driver_open,
    sys_driver_close,
    sys_driver_start,
    sys_driver_stop,
    sys_driver_getinfo,
    sys_driver_enum,
    sys_driver_ioctl,

    // ========================================
    // SYSCALLS - HARDWARE INFORMATION
    // ========================================

    sys_cpu_getinfo,
    sys_cpu_getcount,
    sys_cpu_getvendor,
    sys_cpu_getfeatures,
    sys_gpu_enum,
    sys_gpu_getinfo,
    sys_gpu_getmemory,
    sys_ram_getinfo,
    sys_firmware_getinfo,
    sys_bios_getinfo,
    sys_hardware_enum,
    sys_hardware_getinfo,

    // ========================================
    // SYSCALLS - NETWORK INTERFACE
    // ========================================

    sys_net_enum,
    sys_net_getinfo,
    sys_net_enable,
    sys_net_disable,
    sys_net_getip,
    sys_net_setip,
    sys_net_getmac,
    sys_net_getgateway,
    sys_net_getdns,
    sys_net_setdns,
    sys_net_getstate,

    // ========================================
    // SYSCALLS - SOCKET MANAGEMENT
    // ========================================

    sys_socket_create,
    sys_socket_close,
    sys_socket_connect,
    sys_socket_bind,
    sys_socket_listen,
    sys_socket_accept,
    sys_socket_send,
    sys_socket_recv,
    sys_socket_shutdown,
    sys_socket_getinfo,
    sys_socket_setopt,
    sys_socket_getopt,
    sys_socket_getpeer,
    sys_socket_getlocal,

    // ========================================
    // SYSCALLS - IPC
    // ========================================

    sys_pipe_create,
    sys_pipe_close,
    sys_pipe_read,
    sys_pipe_write,
    sys_shm_create,
    sys_shm_open,
    sys_shm_close,
    sys_shm_map,
    sys_shm_unmap,
    sys_ipc_send,
    sys_ipc_recv,
    sys_ipc_create,
    sys_ipc_connect,
    sys_ipc_close,

    // ========================================
    // SYSCALLS - SYNCHRONIZATION
    // ========================================

    sys_mutex_create,
    sys_mutex_destroy,
    sys_mutex_lock,
    sys_mutex_trylock,
    sys_mutex_unlock,
    sys_semaphore_create,
    sys_semaphore_wait,
    sys_semaphore_post,
    sys_semaphore_destroy,
    sys_event_create,
    sys_event_signal,
    sys_event_wait,
    sys_event_reset,
    sys_event_destroy,

    // ========================================
    // SYSCALLS - USER AND SECURITY
    // ========================================

    sys_user_getid,
    sys_user_getname,
    sys_user_getgroups,
    sys_user_getinfo,
    sys_permission_check,
    sys_permission_set,
    sys_process_gettoken,
    sys_token_getinfo,
    sys_token_close,
    sys_privilege_check,
    sys_privilege_enable,
    sys_privilege_disable,

    // ========================================
    // SYSCALLS - ENVIRONMENT
    // ========================================

    sys_env_get,
    sys_env_set,
    sys_env_delete,
    sys_env_enum,
    sys_getcwd,
    sys_chdir,
    sys_gethome,
    sys_gettemp,

    // ========================================
    // SYSCALLS - TIME AND CLOCK
    // ========================================

    sys_clock_gettime,
    sys_clock_getfreq,
    sys_time_getdate,
    sys_time_getzone,
    sys_timer_create,
    sys_timer_start,
    sys_timer_stop,
    sys_timer_reset,
    sys_timer_destroy,

    // ========================================
    // SYSCALLS - SYSTEM EVENTS
    // ========================================

    sys_event_poll,

    sys_event_dispatch,
    sys_signal_send,
    sys_signal_wait,
    sys_notify_create,
    sys_notify_send,
    sys_notify_close,

    // ========================================
    // SYSCALLS - WINDOW MANAGEMENT
    // ========================================

    sys_window_create,
    sys_window_destroy,
    sys_window_show,
    sys_window_hide,
    sys_window_focus,
    sys_window_minimize,
    sys_window_maximize,
    sys_window_restore,
    sys_window_resize,
    sys_window_move,
    sys_window_getsize,
    sys_window_getpos,
    sys_window_settitle,
    sys_window_seticon,
    sys_window_setfullscreen,
    sys_window_setopacity,
    sys_window_poll,

    // ========================================
    // SYSCALLS - INPUT DEVICES
    // ========================================

    sys_input_getkeyboard,
    sys_input_getmouse,
    sys_input_key_state,
    sys_input_mouse_state,
    sys_input_getposition,
    sys_input_setposition,
    sys_input_getwheel,
    sys_input_enum,
    sys_input_getinfo,

    // ========================================
    // SYSCALLS - GRAPHICS
    // ========================================

    sys_display_enum,
    sys_display_getinfo,
    sys_display_getresolution,
    sys_display_setresolution,
    sys_display_getrefresh,
    sys_display_getmode,
    sys_graphics_create,
    sys_graphics_destroy,
    sys_graphics_present,
    sys_graphics_clear,
    sys_graphics_vsync,

    // ========================================
    // SYSCALLS - AUDIO
    // ========================================

    sys_audio_enum,
    sys_audio_getinfo,
    sys_audio_open,
    sys_audio_close,
    sys_audio_play,
    sys_audio_pause,
    sys_audio_stop,
    sys_audio_volume,
    sys_audio_getvolume,
    sys_audio_getstate,

    // ========================================
    // SYSCALLS - SERVICES
    // ========================================

    sys_service_enum,
    sys_service_open,
    sys_service_close,
    sys_service_start,
    sys_service_stop,
    sys_service_restart,
    sys_service_getstate,
    sys_service_getinfo,

    // ========================================
    // SYSCALLS - LIBRARY MANAGEMENT
    // ========================================

    sys_libload,
    sys_libunload,
    sys_libsymbol,
    sys_libexists,
    sys_libgetinfo,

    // ========================================
    // SYSCALLS - POWER MANAGEMENT
    // ========================================

    sys_power_getstate,
    sys_power_getbattery,
    sys_power_suspend,
    sys_power_hibernate,
    sys_power_setmode,
    sys_power_getmode,

    // ========================================
    // SYSCALLS - BOOT AND FIRMWARE
    // ========================================

    sys_boot_getinfo,
    sys_boot_getdevice,
    sys_firmware_getvariable,
    sys_firmware_setvariable,

    // ========================================
    // SYSCALLS - CLIPBOARD
    // ========================================

    sys_clipboard_get,
    sys_clipboard_set,
    sys_clipboard_clear,
    sys_clipboard_has,

    // ========================================
    // SYSCALLS - LOCALE
    // ========================================

    sys_locale_get,
    sys_locale_set,
    sys_locale_getlanguage,
    sys_locale_getcountry,
    sys_locale_getencoding,

    // ========================================
    // SYSCALLS - PRINTING
    // ========================================

    sys_printer_enum,
    sys_printer_open,
    sys_printer_close,
    sys_printer_getinfo,
    sys_printer_submit,

    // ========================================
    // SYSCALLS - DEBUGGING
    // ========================================

    sys_debug_output,
    sys_debug_break,
    sys_debug_gettrace,
    sys_debug_getregisters,
    sys_debug_getprocess,

    // ========================================
    // SYSCALLS - DATE AND TIME
    // ========================================

    sys_date_get,
    sys_date_gettime,
    sys_date_getdatetime,
    sys_date_getyear,
    sys_date_getmonth,
    sys_date_getday,
    sys_date_gethour,
    sys_date_getminute,
    sys_date_getsecond,
    sys_date_getmillisecond,
    sys_date_getweekday,
    sys_date_getyearday,
    sys_date_getweek,
    sys_date_getdaysinmonth,
    sys_date_isleapyear,

    // ========================================
    // SYSCALLS - CONSOLE
    // ========================================

    sys_console_input,
    sys_console_clear,
    sys_console_setcolor,
    sys_console_resetcolor,
    sys_console_settitle,
    sys_console_gettitle,
    sys_console_getsize,
    sys_console_getmode,
    sys_console_setmode,
    sys_console_isenabled,

    localaddr,
    async_arg,
    task_getarg,
    task_await,
    task_input_create,
    task_await_ptr,
    async_context,
    async_result,
    atomic_loadr,
    atomic_storer,
    atomic_addr,
    atomic_subr,
    task_retain,
    task_release,
    task_worker_release,
    generator_create,
    generator_context,
    generator_arg,
    generator_cancelled,
    generator_yield,
    generator_done,
    managed_retain,
    managed_release,
    obj_new,
    module_load,
    module_has,
    module_getproc,

    opcode_count,
};

// Comparison performed by fcmp. The code is passed as the fourth operand.
enum class FloatCompare : uint8_t
{
    Equal,
    NotEqual,
    Less,
    LessEqual,
    Greater,
    GreaterEqual
};

constexpr uint16_t kOpcodeCount = static_cast<uint16_t>(opcodes::opcode_count);

#endif
