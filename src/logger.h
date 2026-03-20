#include "preprocessor_magic.h"
#include "escape_codes.h"

#include <stdio.h>
#include <errno.h>


/*******************************************************************************
 *                         IN-CODE REPORTING TOOLS
*******************************************************************************/
#define TODO(x)     DO_PRAGMA(message (BOLD BLUE "\nTODO: " MODE_RESET CYAN x MODE_RESET))
#define NOTE(x)     DO_PRAGMA(message (BOLD YELLOW "\nNOTE: " MODE_RESET x))
#define WARN(x)     MAKE_PRAGMA(GCC warning STR_(Warning: x))
#define ERROR(msg)  MAKE_PRAGMA(GCC error STR_(Error: msg))

#define DEBUG_COLOR 214
#define INFO_COLOR  239
#define WARN_COLOR  207
#define ERROR_COLOR 196
#define IMPORTANT_COLOR 46
#define REACH_COLOR 57

#define LOGFD 2

#ifdef LOGPOSITION
#define __logfmtfd_out(fd, fmt, ...)    \
    dprintf(fd, __FILE__ " (%d): "  fmt, __LINE__, ## __VA_ARGS__);
#else
#define __logfmtfd_out(fd, fmt, ...)    \
    dprintf(fd, fmt, ## __VA_ARGS__)
#endif

#ifdef MAKELOGS
#define LOGFMTFD(fd, fmt, ...) __logfmtfd_out(fd, fmt, ## __VA_ARGS__)
#define LOGFMT(fmt, ...) LOGFMTFD(LOGFD, fmt, ## __VA_ARGS__)
#define LOGERRNO(fmt, ...)  \
    LOGFMT("%d - %s\n" fmt, errno, strerror(errno), ## __VA_ARGS__)

#ifndef NDEBUG
#define log_debug(fmt, ...)     \
    LOGFMT(BOLD COLORS256(DEBUG_COLOR)"DEBUG: " MODE_RESET fmt, ## __VA_ARGS__)
#else
#define log_debug(fmt, ...)     ;
#endif /* NDEBUG */

#define log_info(fmt, ...)      \
    LOGFMT(BOLD COLORS256(INFO_COLOR) "INFO:  " MODE_RESET fmt, ## __VA_ARGS__)
#define log_warn(fmt, ...)      \
    LOGFMT(BOLD COLORS256(WARN_COLOR) "WARN:  " MODE_RESET fmt, ## __VA_ARGS__)
#define log_error(fmt, ...)     \
    LOGFMT(BOLD COLORS256(ERROR_COLOR)"ERROR: " MODE_RESET fmt, ## __VA_ARGS__)
#define log_important(fmt, ...) \
    LOGFMT(BOLD BLINKING COLORS256(IMPORTANT_COLOR)" > " MODE_RESET fmt, ## __VA_ARGS__)

#define log_reach   __logfmtfd_out(LOGFD, BOLD COLORS256(REACH_COLOR)"Reached %d.\n" MODE_RESET, __LINE__)

#else
#define LOGFMTFD(fd, fmt, ...)  ;
#define LOGFMT(fmt, ...)        ;
#define LOGERRNO(fmt, ...)      ;

#define log_debug(fmt, ...)     ;
#define log_info(fmt, ...)      ;
#define log_warn(fmt, ...)      ;
#define log_error(fmt, ...)     ;
#define log_important(fmt, ...) ;

#endif /* MAKELOGS */
    
