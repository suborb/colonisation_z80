/* Which tune plays.  The front end asks once a frame; nothing here is a rule, nor saved.  In code bank M (bank 41).
   TABLE (the Amiga program's hunks 9, 65 and 66): the background music is one of 26 pieces.  A mood says which of them may come next: 1 the quiet ones, 2 the lively ones, 3 independence, 4 the military ones,
   5 a tribe's, 6 the Aztecs', 7 the Incas'; it holds for one choice, and without one it is any of the first twelve, or now and then a march (at war for independence the other way round).
   What happens sets a mood or asks for a tune of its own (its hunks 45 to 96, by the text that is shown then); the tune that plays fades away first.
   WINDOWS: @SOUNDOPTIONS, @PICKMUSIC.  PORT: a second's silence between the tunes. */
#pragma codeseg BANK_41
#pragma constseg BANK_41
#pragma bssseg BANK_41
#include "plat.h"
#include "game.h"
#include "texts.h"
#include "music.h"

#define TUNE 0x80                       /* a tune of its own */
#define LATER 0x40                      /* a mood for the next choice: what plays goes on */
#define INDEPENDENT 3
#define MARTIAL 4
#define VILLAGE 5
#define NOTHING 255
#define PAUSE_FRAMES 50

static const uint8_t mood_from[8] = { 0, 1, 8, 13, 19, 23, 25, 26 }, mood_n[8] = { 0, 7, 5, 6, 4, 1, 1, 1 };       /* pieces, from 1 */
static const uint8_t mood_ends[6] = { 6, 12, 18, 22, 24, 25 };
static const uint8_t what_then[][2] = {
    { T_LOSTCITY1, TUNE | TUNE_BONNY }, { T_LOSTCITY2, TUNE | TUNE_HORNPIPE }, { T_LOSTCITY4, TUNE | TUNE_NATIVES }, { T_LOSTCITY3, 2 }, { T_LOSTCITY7, 2 }, { T_LOSTCITY9, 2 },
    { T_BURIAL2, TUNE | TUNE_FIDDLERS }, { T_BURIAL3, TUNE | TUNE_FIDDLERS }, { T_SCREWED, TUNE | TUNE_VICTORY }, { T_LOOTCASH, TUNE | TUNE_FIDDLERS }, { T_KINGFRIGATE, TUNE | TUNE_HORNPIPE },
    { T_WHACKINDIANS, MARTIAL }, { T_HAVETREATY, MARTIAL }, { T_PROVOKE, MARTIAL }, { T_THREATS, MARTIAL }, { T_OLDPEACEMANLY, MARTIAL }, { T_WITHDRAW, MARTIAL }, { T_MERCENARY, MARTIAL },
    { T_EUROPEWIN, MARTIAL }, { T_INDIANWIN0, TUNE | TUNE_VICTORY }, { T_INDIANBURNCOLONY2, TUNE | TUNE_VICTORY }, { T_RAIDWREAK, TUNE | TUNE_VICTORY }, { T_LOOT, 2 }, { T_LOOT2, 2 },
    { T_SHIPDAMAGE, 1 }, { T_SHIPSUNK, 1 }, { T_SUCCESSION, INDEPENDENT }, { T_DECLARE, INDEPENDENT }, { T_MERCENARIES, INDEPENDENT }, { T_WINNING, INDEPENDENT }, { T_LOSING1, 1 },
    { T_KINGWIFE, LATER | 2 }, { T_KINGWAR, LATER | 2 }, { T_KINGNAVACT, LATER | 2 }, { T_KINGSTAMPACT, LATER | 2 }
};
static const uint8_t cut_music[13] = { 0, 0, TUNE | TUNE_NATIVES, TUNE | TUNE_TENOCHTITLAN, TUNE | TUNE_INCAS, TUNE | TUNE_HORNPIPE, 0, 0, 2, 0, 0, 0, INDEPENDENT };        /* by woodcut */

static uint8_t playing = NOTHING, next = NOTHING, mood, after, now, once, silence, was_talk, was_score, at_title;       /* now: the mood of the piece that plays */
static uint16_t clock;

static void start(uint8_t t)
{
    playing = t;
    plat_tune(tune_page[t], tune_at[t]);
}

static void fade(void)
{
    if (tune_on == 1)
        tune_on = 2;
}

static void react(uint8_t what)
{
    if (!what || !(music_on & EVENT_MUSIC))
        return;
    if (what & TUNE) {
        what &= ~TUNE;
        if (what == playing && tune_on)
            return;
        next = what;
        now = 0;
        fade();
    } else if (what & LATER)
        mood = what & ~LATER;
    else {
        mood = what;
        if (now != what || !tune_on) {
            once = 1;
            next = NOTHING;
            fade();
        }
    }
}

static void choose(void)
{
    static uint8_t from, n, k, t;

    from = rebellion != 0 ? 13 : 1;
    n = rebellion != 0 ? 6 : 12;
    if (!(clock % (rebellion != 0 ? 5 : 9))) {
        from = 14 - from;
        n = rebellion != 0 ? 12 : 11;
    }
    if (mood) {
        from = mood_from[mood];
        n = mood_n[mood];
    }
    k = (clock >> 4) % n;
    for (t = n; t && piece[from + k - 1] == playing; t--)           /* not the same again */
        k = k + 1 == n ? 0 : k + 1;
    from += k;
    t = piece[from - 1];
    for (now = 0; now < 6 && from > mood_ends[now]; now++)
        ;
    now++;
    mood = after;
    after = 0;
    start(t);
}

void music_frame(uint8_t face, uint8_t cut) __banked
{
    static uint8_t i;

    clock = clock * 5 + 1 + px;
    if (told_id != NOTHING) {
        for (i = 0; i < sizeof what_then / 2; i++)
            if (what_then[i][0] == told_id)
                react(what_then[i][1]);
        told_id = NOTHING;
    }
    if (face < 16)                                                  /* a chief: chief 0 is the Incas', 1 the Aztecs' */
        react(face < 2 ? 7 : face < 4 ? 6 : VILLAGE);
    if (cut < 13)
        react(cut_music[cut]);
    if (talk && !was_talk && talk < NEW_WAR) {
        i = home_of(t_them);
        react(i == 2 ? TUNE | TUNE_SPANISH : i == 3 ? TUNE | TUNE_DUTCH : 0);
    }
    was_talk = talk;
    if (scoring && !was_score)
        react(INDEPENDENT);
    was_score = scoring;
    if (title && !at_title)
        react(TUNE | TUNE_JINE);
    if (!title && at_title) {                                       /* the game begins, or goes on */
        react(rebellion != 0 ? INDEPENDENT : 1);
        after = rebellion != 0 ? 0 : 2;
    }
    at_title = title;
    if (tune_on) {
        silence = PAUSE_FRAMES;
        return;
    }
    if (next != NOTHING) {
        i = next;
        next = NOTHING;
        start(i);
    } else if (silence)
        silence--;
    else if (once || (music_on & BACKGROUND_MUSIC)) {
        once = 0;
        choose();
    }
}

void music_pick(uint8_t line) __banked                              /* the music menu: its first two lines are switches, then the tunes */
{
    if (line < 2) {
        music_on ^= 1 << line;
        if (!(music_on & (BACKGROUND_MUSIC | EVENT_MUSIC)) || (!line && !(music_on & BACKGROUND_MUSIC)))
            fade();
    } else {
        next = line - 2;
        fade();
    }
}
