/* Notes on what a move or an ability does outside of battle (Gen IV and V). Names are compared by letters only. */
#ifndef FIELDNOTE_H
#define FIELDNOTE_H
#include <string.h>
typedef struct { const char *n, *t; } FieldNote;
static const FieldNote fnMoves[] = {
    { "cut", "HM/field move: cuts down small trees that block the way." },
    { "fly", "HM/field move: flies you to any town you have visited." },
    { "surf", "HM/field move: lets you cross water." },
    { "strength", "HM/field move: pushes heavy boulders." },
    { "rocksmash", "Field move: smashes cracked rocks. They can hide items or Pokemon." },
    { "waterfall", "HM/field move: climbs up waterfalls." },
    { "whirlpool", "HM/field move: lets you cross whirlpools." },
    { "dive", "HM/field move: dives underwater at dark deep-water spots." },
    { "rockclimb", "HM/field move: climbs steep rocky walls." },
    { "defog", "HM/field move: clears away thick fog." },
    { "flash", "Field move: lights up dark caves." },
    { "teleport", "Field move: returns you to the last Pokemon Center you used." },
    { "dig", "Field move: escapes from a cave or dungeon back to its entrance." },
    { "sweetscent", "Field move: draws in wild Pokemon wherever you use it." },
    { "headbutt", "Field move: shakes trees. Some hide Pokemon." },
    { "softboiled", "Field move: restores some HP of a party member from the menu." },
    { "milkdrink", "Field move: restores some HP of a party member from the menu." },
};
static const FieldNote fnAbil[] = {
    { "arenatrap", "Leading the party raises the wild encounter rate." },
    { "illuminate", "Leading the party raises the wild encounter rate." },
    { "noguard", "Leading the party raises the wild encounter rate." },
    { "stench", "Leading the party lowers the wild encounter rate." },
    { "whitesmoke", "Leading the party lowers the wild encounter rate." },
    { "quickfeet", "Leading the party lowers the wild encounter rate." },
    { "sandveil", "Leading the party lowers the encounter rate in a sandstorm." },
    { "snowcloak", "Leading the party lowers the encounter rate in hail." },
    { "static", "Leading the party makes Electric wild Pokemon more likely." },
    { "magnetpull", "Leading the party makes Steel wild Pokemon more likely." },
    { "lightningrod", "Leading the party makes Electric wild Pokemon more likely." },
    { "stormdrain", "Leading the party makes Water wild Pokemon more likely." },
    { "synchronize", "Leading the party often gives wild Pokemon your Nature." },
    { "cutecharm", "Leading the party makes wild Pokemon of the opposite gender more likely." },
    { "pressure", "Leading the party makes higher-level wild Pokemon more likely." },
    { "hustle", "Leading the party makes higher-level wild Pokemon more likely." },
    { "vitalspirit", "Leading the party makes higher-level wild Pokemon more likely." },
    { "intimidate", "Leading the party can keep low-level wild Pokemon away." },
    { "keeneye", "Leading the party can keep low-level wild Pokemon away." },
    { "compoundeyes", "Leading the party makes wild Pokemon hold items more often." },
    { "flamebody", "In the party, Eggs hatch in half the steps." },
    { "magmaarmor", "In the party, Eggs hatch in half the steps." },
    { "pickup", "Now and then picks up an item after a battle." },
    { "honeygather", "Now and then collects Honey after a battle." },
    { "stickyhold", "Leading the party makes fishing bites come more often." },
    { "suctioncups", "Leading the party makes fishing bites come more often." },
};
static const char *fieldNote(int kind, const char *name) {
    char k[24]; int n = 0;
    for (const char *p = name; *p && n < 23; p++) { char c = *p; if (c >= 'A' && c <= 'Z') c = (char)(c + 32); if (c >= 'a' && c <= 'z') k[n++] = c; }
    k[n] = 0;
    if (kind == 1) { for (size_t i = 0; i != sizeof fnMoves / sizeof fnMoves[0]; i++) if (!strcmp(k, fnMoves[i].n)) return fnMoves[i].t; }
    else for (size_t i = 0; i != sizeof fnAbil / sizeof fnAbil[0]; i++) if (!strcmp(k, fnAbil[i].n)) return fnAbil[i].t;
    return NULL;
}
#endif
