/* The names of things.  They are used from both code banks, so they (and their strings: a file's strings all go to its constseg) are in bank 5, which is always there. */
#pragma constseg BANK_5
#include "names.h"

const char *const nation_name[6] = { "England", "France", "Spain", "Netherlands", "Natives", "the King" };
const char new_colony_name[] = "New colony ";
const char nothing_name[] = "nothing";
