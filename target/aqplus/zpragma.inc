// z88dk pragmas for the Aquarius+ build (-subtype=allram: RAM everywhere, no ROM)
#pragma output CRT_ENABLE_STDIO = 0
#pragma redirect fputc_cons = l_ret
#pragma redirect fputc_cons_generic = l_ret
#pragma output CRT_TRIM_BSS = 1
// the code banks are read from colony.dat by plat_init(), not by z88dk's loader
#pragma output CRT_DISABLELOADER = 1
// the stack is below the program: $0200-$0FFF (the bootstrap, which plat_restart() needs again, is in $0000-$01FF)
#pragma output CRT_ORG_CODE = 0x1000
#pragma output REGISTER_SP = 0x1000
