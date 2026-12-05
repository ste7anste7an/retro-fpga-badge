package spi_pkg;
typedef enum logic [15:0] {
    SUCCESS,
    NO_COMMANDS_RAN,
    COMMAND_SENT,
    ERR_CPU_BUSY,
    ERR_INVALID_COMMAND,
    ERR_INVALID_STATE
} return_t;

typedef enum logic [3:0] {
    NONE,
    READ_RAM,
    WRITE_RAM,
    READ_REGISTER,
    WRITE_REGISTER,
    CLEAR_RAM,
    READ_CPU_STATE,
    HALT_CPU,
    START_CPU,
    SET_BREAKPOINT,
    STEP_ONE
} cpu_request_t;
endpackage
