/* What is said of the chosen good on the Europe screen, or when nobody is chosen (port.c).  In code bank N (bank 6), on the Aquarius+ in bank 24: where there is room */
#include "plat.h"
#include "game.h"

#ifdef AQPLUS
#pragma codeseg BANK_24
#pragma constseg BANK_24
#else
#pragma codeseg BANK_6
#pragma constseg BANK_6
#endif

void para_good(void) __banked
{
    if (outsider != A_GOODS_LINE) {
        para_add("Crosses ");
        para_num(gathered());
        para_add(" of ");
        para_num(need + 1);
        para_add(" for an emigrant");
        return;
    }
    para_add(good_name[cur_good]);
    if (boycott >> cur_good & 1) {
        para_add(": boycott. L pays the back taxes, ");
        para_num((uint16_t)asking_price(cur_good) * 500);
    } else {
        para_add(": Europe pays ");
        para_num(bid(cur_good));
        para_add(" and asks ");
        para_num(asking_price(cur_good));
    }
}
