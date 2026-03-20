#ifndef ANSI_ESCAPE_CODES_H
#define ANSI_ESCAPE_CODES_H


/* Sequences */
#define ESC "\x1B"
#define CSI ESC"["
#define DCS ESC"P"
#define OSC ESC"]"


/* Erasing characters */
#define ERASE_DISPLAY           CSI"J"
#define ERASE_CURSOR_SCREEN_END CSI"0J"
#define ERASE_CURSOR_SCREEN_BEG CSI"1J"
#define ERASE_SCREEN            CSI"2J"
#define ERASE_LINE              CSI"2K"

/* Graphics modes */
#define MODE_RESET  CSI"0m"

#define BOLD        CSI"1m"
#define unBOLD      CSI"22m"
#define DIM         CSI"2m"
#define unDIM       CSI"22m"
#define ITALIC      CSI"3m"
#define unITALIC    CSI"23m"    
#define UNDERLINE   CSI"4m"
#define unUNDERLINE CSI"24m"    
#define BLINKING    CSI"5m"
#define unBLINKING  CSI"25m"    
#define INVERSE     CSI"7m"
#define unINVERSE   CSI"27m"    
#define HIDDEN      CSI"8m"
#define unHIDDEN    CSI"28m"    
#define STRIKE      CSI"9m"
#define unSTRIKE    CSI"29m"

/* Colors */

#define BLACK	    CSI"30m"
#define bgBLACK     CSI"40m"
#define RED	        CSI"31m"
#define bgRED       CSI"41m"
#define GREEN	    CSI"32m"
#define bgGREEN     CSI"42m"
#define YELLOW	    CSI"33m"
#define bgYELLOW    CSI"43m"
#define BLUE	    CSI"34m"
#define bgBLUE      CSI"44m"
#define MAGENTA	    CSI"35m"
#define bgMAGENTA   CSI"45m"
#define CYAN	    CSI"36m"
#define bgCYAN      CSI"46m"
#define WHITE	    CSI"37m"
#define bgWHITE     CSI"47m"
#define DEFAULT	    CSI"39m"
#define bgDEFAULT   CSI"49m"


#define COLORS256(x)    "\x1b[38;5;" STR(x) "m"


#endif /* ANSI_ESCAPE_CODES_H */