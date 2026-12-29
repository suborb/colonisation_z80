// z88dk pragmas for the ZX Spectrum Next build.  The game draws everything itself, so none of z88dk's console is wanted.
#pragma output CRT_ENABLE_STDIO = 0
#pragma redirect fputc_cons = l_ret
#pragma redirect fputc_cons_generic = l_ret
// MMU slots 6 and 7 ($C000-$FFFF) are the windows the atlas and Layer 2 pages are mapped into, so the stack must be below them
#pragma output REGISTER_SP = 0xBFFF
// interrupts are off until plat_init() turns the music's on
#pragma output CRT_ENABLE_EIDI = 1
// bank 5 is the NEX's $4000-$7FFF: the map data and palette are assembled there (target/zxn/data.asm)
#pragma output CRT_ORG_BANK_5 = 0x4000
// the program's variables (BSS) are in bank 5 too, above its data, so the whole of $8000-$BFFF is code and stack
#pragma output CRT_ORG_BSS = 0x7100
