/* What is told of the player's towns: the words of the lines that the status line does not have, and which kinds he wants to hear of (the Amiga's Colony Report Options).  In code bank M (bank 41). */
#pragma codeseg BANK_41
#pragma constseg BANK_41
#pragma bssseg BANK_41
#include "game.h"
#include "texts.h"

#define ALWAYS 8
static const uint8_t option_of[] = { 6, 6, 7, 7, 7, 7, 4, 4, ALWAYS, 1, 2, 5 };       /* the bit of town_off for EV_SONS_UP and on */

uint8_t unwanted(uint8_t kind, uint8_t k, uint8_t arg) __banked     /* he does not want to be told, or has been */
{
    static uint8_t i;

    i = ALWAYS;
    if (kind > EV_FULL)
        i = option_of[kind - EV_SONS_UP];
    else if (kind == EV_TAUGHT)
        i = 0;
    else if (kind == EV_TOOLS)
        i = 3;
    if (i != ALWAYS && town_off >> i & 1)
        return 1;
    return (kind == EV_TOOLS || kind == EV_NO_PUPIL || (kind >= EV_NO_FOOD && kind <= EV_OUT_OF)) && still(kind, k, arg);
}

static const char *const maker[] = { "", "distillers", "tobacconists", "weavers", "fur traders", "carpenters", "blacksmiths" };

static void of_liberty(const char *a, const char *b)                /* a, how many, b */
{
    para_add(a);
    para_num(ev_arg);
    para_add(b);
}

void town_words(uint8_t much) __banked                              /* of ev_kind (EV_FULL and on), in town ev_col, with ev_arg */
{
    para_town(ev_col);
    para_add(": ");
    if (ev_kind == EV_FULL) {
        para_add("the warehouse is full of ");
        para_add(good_name[ev_arg]);
        if (much) {
            para_add(", ");
            para_num(much);
            para_add(" lost");
        }
    } else if (ev_kind == EV_SONS_UP)
        of_liberty("Sons of Liberty up to ", "%");
    else if (ev_kind == EV_SONS_DOWN)
        of_liberty("Sons of Liberty down to ", "%");
    else if (ev_kind == EV_MAJORITY)
        of_liberty("a majority of rebels (", "%), +1 production");
    else if (ev_kind == EV_ALL_REBELS)
        tell_part(T_OURPOWERS, 30);
    else if (ev_kind == EV_NOT_ALL)
        of_liberty("rebels down to ", "%, only +1 production");
    else if (ev_kind == EV_NO_MAJORITY)
        of_liberty("rebels down to ", "%, no bonus now");
    else if (ev_kind == EV_INEFFICIENT)
        tell_part(T_OURPOWERS, 29);
    else if (ev_kind == EV_EFFICIENT)
        tell_part(T_OURPOWERS, 31);
    else if (ev_kind == EV_NO_FOOD)
        tell_part(T_OURPOWERS, 32);
    else if (ev_kind == EV_LOW_FOOD) {
        para_add("only ");
        para_num(much);
        para_add(" food left");
    } else if (ev_kind == EV_OUT_OF) {
        para_add("out of ");
        para_add(good_name[ev_arg]);
        para_add(", no work for ");
        para_add(ev_arg == G_TOOLS ? "gunsmiths" : maker[ev_arg]);
    } else {
        para_add("a new cargo of ");
        para_add(good_name[ev_arg]);
        para_add(" is ready");
    }
}

uint8_t here_due(uint8_t europe) __banked               /* asked once a frame in a town and in Europe */
{
    if (units_full && (europe || open_col != 255) && tale_due()) {
        box_up = TOWN_UP;                               /* (the box stands over what is there) */
        return TALE_BOX;
    }
    return tutor_here(europe);
}
