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
#include "combat.h"
#include "sounds.h"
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

/* ---- the sound effects.  TABLE (the Amiga program's calls of its hunk 66, most in 86, the fights): which is played for what.  A new one takes the place of the last.
   PORT: a fight is told at once here, so the shot and what comes of it are played one after the other, the second when the first has had SHOT_FRAMES; of what a turn has brought the most important thing,
   which is the one that is told, is heard; and the Amiga's two for a unit that enters the place it has taken (68, 69) are left out. ---- */
#define SHOT 254                        /* muskets, or a cannon when ev_arg is a ship or a gun */
#define SHOT_FRAMES 60
#define ARTILLERY 11
static const uint8_t news_sound[][3] = {
    { EV_BUILT, SND_HAMMERS, NOTHING }, { EV_PARTY, SND_TEA_PARTY, NOTHING }, { EV_BEATEN, SHOT, NOTHING }, { EV_STOLEN, SND_RAID_STORES, NOTHING }, { EV_LOOTED, SND_RAID_GOLD, NOTHING },
    { EV_BURNT, SND_FIRE, NOTHING }, { EV_KILLED, SND_MUSKETS, SND_VILLAGE_GONE }, { EV_LOST, SHOT, NOTHING }, { EV_DESTROYED, SND_MUSKETS, SND_FIRE }, { EV_TAKEN, SND_MUSKETS, SND_TOWN_TAKEN },
    { EV_EVADED, SND_CANNON, NOTHING }
};
static uint8_t first = NOTHING, second = NOTHING, shot_left, was_fight;

static uint8_t big(uint8_t type) { return type == ARTILLERY || is_ship(type); }

static void fight_sound(void)
{
    static uint8_t k, place, lost;

    first = big(f_kind) || f_who == ARTILLERY ? SND_CANNON : f_kind == 4 || f_kind == 5 || f_kind == 7 || f_kind == 8 ? SND_CAVALRY : SND_MUSKETS;
    second = NOTHING;
    if (f_end == EVADED)
        return;
    lost = f_kind;
    if (f_end == WON) {
        lost = f_who;
        place = colony_at(f_x, f_y) != NOTHING;
        for (k = 0; k < nv; k++)
            if (wx[k] == f_x && wy[k] == f_y)
                place = 1;
        second = f_town == TAKEN ? SND_TOWN_TAKEN : f_town == SMALLER ? SND_VILLAGE_HIT : f_town == BURNT ? SND_VILLAGE_GONE : first == SND_CANNON ? SND_CANNON_HIT : place ? SND_STORMED : SND_MUSKETS;
    }
    if (is_ship(lost))
        second = f_fate == DAMAGED ? SND_SHIP_HIT : SND_SHIP_SUNK;
}

static void told_sound(void)
{
    static uint8_t i;

    second = NOTHING;
    if (ev_kind == EV_FORT) {
        first = SND_CANNON;
        if (ev_arg != FORT_MISSED)
            second = ev_arg == FORT_HIT ? SND_SHIP_HIT : SND_SHIP_SUNK;
        return;
    }
    if (ev_kind == EV_SHIP_HIT) {                                   /* by raiders in the port, by the town's guns, or at sea */
        first = ev_col != NOTHING && ev_arg != OUR_GUNS ? SND_TOWN_TAKEN : SND_CANNON;
        second = ev_col != NOTHING ? SND_SHIP_SUNK : SND_SHIP_HIT;
        return;
    }
    for (i = 0; i < sizeof news_sound / 3; i++)
        if (news_sound[i][0] == ev_kind) {
            first = news_sound[i][1];
            second = news_sound[i][2];
        }
    if (first != SHOT)
        return;
    first = big(ev_arg) ? SND_CANNON : SND_MUSKETS;
    if (ev_kind == EV_BEATEN && ev_arg == TOWNSMEN)
        first = SND_RAID_FAILED;
    else if (ev_kind == EV_LOST && is_ship(ev_arg))
        second = SND_SHIP_SUNK;
}

static void sound_frame(void)
{
    if (noise != NOTHING) {
        first = noise;
        second = noise = NOTHING;
    }
    if (told_id != NOTHING) {
        if (told_id == T_CHIEFKILL)
            noise = SND_SCOUT_KILLED;
        if (told_id == T_HERESY1)
            noise = SND_FIRE;
        if (told_id == T_WINNING)
            noise = SND_VICTORY;
    }
    if (fight == RESULT && was_fight != RESULT && f_end != CASHED)
        fight_sound();
    was_fight = fight;
    if (news == 1) {
        news = 2;                                                   /* (heard) */
        told_sound();
    }
    if (shot_left)
        shot_left--;
    if (first == NOTHING) {
        if (shot_left)
            return;
        first = second;
        second = NOTHING;
    }
    if (first != NOTHING) {
        if (music_on & SOUND_EFFECTS)
            plat_sound(first);
        shot_left = SHOT_FRAMES;
    }
    first = NOTHING;
}

void music_frame(uint8_t face, uint8_t cut) __banked
{
    static uint8_t i;

    clock = clock * 5 + 1 + px;
    sound_frame();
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

void music_pick(uint8_t line) __banked                              /* the music menu: its first three lines are switches, then the tunes */
{
    if (line < 3) {
        music_on ^= 1 << line;
        if (line < 2 && (!(music_on & (BACKGROUND_MUSIC | EVENT_MUSIC)) || (!line && !(music_on & BACKGROUND_MUSIC))))
            fade();
    } else {
        next = line - 3;
        fade();
    }
}
