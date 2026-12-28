/* The names of things.  They are used from both code banks, so they (and their strings: a file's strings all go to its constseg) are in bank 5, which is always there. */
#pragma constseg BANK_5
#include "names.h"

const char *const power_name[4] = { "England", "France", "Spain", "Netherlands" };
const char *const port_name[4] = { "London", "La Rochelle", "Seville", "Amsterdam" };
const char *nation_name[6] = { "England", "France", "Spain", "Netherlands", "Natives", "the King" };
const char new_colony_name[] = "New colony ";
const char nothing_name[] = "nothing";
