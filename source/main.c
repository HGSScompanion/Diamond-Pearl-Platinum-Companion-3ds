#include <3ds.h>
#include <citro2d.h>
#include <stdio.h>
#include <stddef.h>
#include <math.h>
#include <stdbool.h>
#include <stdlib.h>
#include <stdarg.h>
#include <string.h>
#include <ctype.h>
#include <strings.h>
#include <time.h>
#include <sys/stat.h>
#include "version.h"

/* group: 'A','B','C' for Pokemon, 0 for items.
   level: 0 for items.
   weight: 1-100, used for encounter-rate math. */
typedef struct {
    const char *name;
    int steps;
    int level;
    char group;
    int weight;
    const char *moves;   /* Pokemon only: comma-separated move list */
    const char *held;    /* Pokemon only: held item, or NULL */
} Entry;


typedef struct {
    const char *name;
    const char *unlock;
    const char *advTypes;
    const Entry *pokemon;
    int nPokemon;
    const Entry *items;
    int nItems;
} Course;


/* P(name, level, group, steps, weight, moves, held)   I(name, steps, weight) */
#define P(n, l, g, s, w, m, h) {n, s, l, g, w, m, h}
#define I(n, s, w)             {n, s, 0, 0, w, NULL, NULL}
#define COUNT(a) ((int)(sizeof(a) / sizeof((a)[0])))

/* ---------- Refreshing Field ---------- */
static const Entry c00_p[] = {
    P("Kangaskhan", 8, 'A', 3000, 50, "Comet Punch, Leer, Fake Out", NULL), P("Doduo", 8, 'A', 2000, 70, "Peck, Growl, Quick Attack", NULL),
    P("Nidoran (F)", 5, 'B', 500, 75, "Growl, Scratch", NULL), P("Nidoran (M)", 5, 'B', 500, 75, "Leer, Peck", NULL),
    P("Pidgey", 5, 'C', 0, 100, "Tackle, Sand-Attack", NULL), P("Sentret", 5, 'C', 0, 100, "Scratch, Foresight, Defense Curl", NULL)
};

static const Entry c00_i[] = {
    I("Revive", 2500, 20), I("Full Heal", 2000, 20), I("Burn Heal", 1000, 30),
    I("Ice Heal", 900, 30), I("Chesto Berry", 800, 30), I("Awakening", 700, 40),
    I("Cheri Berry", 600, 50), I("Parlyz Heal", 500, 50), I("Oran Berry", 300, 50),
    I("Potion", 0, 100)
};


/* ---------- Noisy Forest ---------- */
static const Entry c01_p[] = {
    P("Wobbuffet", 15, 'A', 4000, 30, "Counter, Mirror Coat, Safeguard, Destiny Bond", NULL), P("Bellsprout", 8, 'A', 3000, 70, "Vine Whip, Growth", NULL),
    P("Venonat", 6, 'B', 700, 89, "Tackle, Disable, Foresight, Supersonic", NULL), P("Paras", 6, 'B', 700, 89, "Scratch, Stun Spore, PoisonPowder", NULL),
    P("Oddish", 5, 'C', 0, 100, "Absorb, Sweet Scent", NULL), P("Spearow", 5, 'C', 0, 100, "Peck, Growl, Leer", NULL)
};

static const Entry c01_i[] = {
    I("Net Ball", 5000, 30), I("Revive", 2500, 20), I("Green Shard", 2000, 20),
    I("Ether", 1000, 5), I("Energy Root", 900, 10), I("EnergyPowder", 800, 50),
    I("Big Mushroom", 700, 10), I("Pecha Berry", 500, 50), I("TinyMushroom", 200, 50),
    I("Cheri Berry", 0, 100)
};


/* ---------- Rugged Road ---------- */
static const Entry c02_p[] = {
    P("Magby", 9, 'A', 5000, 50, "Smog, Leer, Ember, Sunny Day", NULL), P("Onix", 9, 'A', 4000, 80, "Harden, Bind, Screech, Rock Throw", NULL),
    P("Machop", 7, 'B', 1000, 92, "Low Kick, Leer, Focus Energy", NULL), P("Ponyta", 7, 'B', 1000, 92, "Growl, Tackle, Tail Whip", NULL),
    P("Hoothoot", 6, 'C', 0, 100, "Tackle, Growl, Foresight, Hypnosis", NULL), P("Geodude", 8, 'C', 0, 100, "Defense Curl, Mud-Slap, Rock Polish", NULL)
};

static const Entry c02_i[] = {
    I("PP Up", 7000, 3), I("Hard Stone", 5000, 10), I("Red Shard", 3000, 20),
    I("Star Piece", 2000, 20), I("Full Heal", 1500, 20), I("Super Repel", 1000, 20),
    I("Burn Heal", 800, 20), I("Antidote", 500, 40), I("Escape Rope", 100, 50),
    I("Repel", 0, 100)
};


/* ---------- Beautiful Beach ---------- */
static const Entry c03_p[] = {
    P("Psyduck", 10, 'A', 4000, 70, "Water Sport, Scratch, Tail Whip, Water Gun", NULL), P("Staryu", 10, 'A', 5000, 60, "Tackle, Harden, Water Gun, Rapid Spin", NULL),
    P("Slowpoke", 8, 'B', 1000, 87, "Curse, Yawn, Tackle, Growl", NULL), P("Poliwag", 8, 'B', 1500, 87, "Water Sport, Bubble, Hypnosis", NULL),
    P("Sunkern", 6, 'C', 0, 100, "Absorb, Growth, Mega Drain", NULL), P("Wooper", 6, 'C', 0, 100, "Water Gun, Tail Whip, Mud Sport", NULL)
};

static const Entry c03_i[] = {
    I("Dive Ball", 5000, 30), I("Big Pearl", 4000, 20), I("Blue Shard", 3000, 20),
    I("Heart Scale", 2000, 20), I("Leppa Berry", 1800, 20), I("Full Heal", 1500, 30),
    I("Aspear Berry", 1000, 20), I("Soda Pop", 800, 50), I("Rawst Berry", 100, 40),
    I("Fresh Water", 0, 100)
};


/* ---------- Suburban Area ---------- */
static const Entry c04_p[] = {
    P("Elekid", 11, 'A', 5000, 15, "Quick Attack, Leer, Low Kick, ThunderPunch", NULL), P("Magnemite", 11, 'A', 4000, 40, "Metal Sound, Tackle, ThunderShock, Supersonic", NULL),
    P("Magnemite", 8, 'B', 1000, 85, "Metal Sound, Tackle, ThunderShock", NULL), P("Murkrow", 11, 'B', 1000, 45, "Peck, Astonish, Pursuit, Haze", NULL),
    P("Hoothoot", 7, 'C', 0, 100, "Tackle, Growl, Foresight, Hypnosis", NULL), P("Rattata", 7, 'C', 0, 100, "Tackle, Tail Whip, Quick Attack, Focus Energy", NULL)
};

static const Entry c04_i[] = {
    I("PP Up", 5000, 3), I("Guard Spec.", 2000, 30), I("X Sp. Def", 1500, 30),
    I("X Special", 1250, 30), I("Dire Hit", 1000, 30), I("X Accuracy", 750, 30),
    I("X Speed", 500, 30), I("X Defend", 250, 30), I("X Attack", 100, 30),
    I("Potion", 0, 100)
};


/* ---------- Dim Cave ---------- */
static const Entry c05_p[] = {
    P("Smoochum", 12, 'A', 5000, 50, "Pound, Lick, Sweet Kiss, Avalanche", NULL), P("Gastly", 15, 'A', 5000, 20, "Hypnosis, Spite, Curse, Destiny Bond", NULL),
    P("Gastly", 10, 'B', 1000, 92, "Hypnosis, Lick, Spite, Mean Look", NULL), P("Onix", 10, 'B', 1000, 92, "Harden, Bind, Screech, Rock Throw", NULL),
    P("Zubat", 8, 'C', 0, 100, "Leech Life, Supersonic", NULL), P("Machop", 8, 'C', 0, 100, "Low Kick, Leer, Focus Energy", NULL)
};

static const Entry c05_i[] = {
    I("TM18 Rain Dance", 6000, 20), I("SilverPowder", 5000, 5), I("Yellow Shard", 4500, 20),
    I("Elixir", 3000, 5), I("Persim Berry", 2500, 20), I("Max Potion", 2000, 10),
    I("Max Ether", 1500, 5), I("Hyper Potion", 1000, 20), I("Ether", 500, 20),
    I("Sitrus Berry", 0, 100)
};


/* ---------- Blue Lake ---------- */
static const Entry c06_p[] = {
    P("Dratini", 10, 'A', 5000, 30, "Wrap, Leer, Thunder Wave", NULL), P("Poliwag", 15, 'A', 4000, 60, "Water Sport, Hypnosis, DoubleSlap, Belly Drum", NULL),
    P("Krabby", 12, 'B', 500, 72, "ViceGrip, Leer, Harden, Crabhammer", NULL), P("Shellder", 12, 'B', 500, 92, "Tackle, Withdraw, Supersonic", NULL),
    P("Goldeen", 9, 'C', 0, 100, "Peck, Tail Whip, Water Sport, Supersonic", NULL), P("Tentacool", 9, 'C', 0, 100, "Poison Sting, Supersonic, Constrict", NULL)
};

static const Entry c06_i[] = {
    I("TM11 Sunny Day", 5000, 20), I("Net Ball", 4000, 10), I("Dive Ball", 3500, 10),
    I("Lum Berry", 3000, 15), I("Star Piece", 2500, 5), I("Stardust", 2000, 20),
    I("Sitrus Berry", 1000, 20), I("Pearl", 500, 5), I("Leppa Berry", 100, 20),
    I("Fresh Water", 0, 100)
};


/* ---------- Town Outskirts ---------- */
static const Entry c07_p[] = {
    P("Abra", 15, 'A', 5000, 40, "Teleport", NULL), P("Voltorb", 15, 'A', 3000, 60, "Tackle, SonicBoom, Spark, Rollout", NULL),
    P("Koffing", 13, 'B', 1500, 75, "Tackle, Smog, SmokeScreen, Selfdestruct", NULL), P("Grimer", 13, 'B', 1500, 92, "Pound, Harden, Mud-Slap, Disable", NULL),
    P("Rattata", 16, 'C', 0, 100, "Focus Energy, Bite, Pursuit, Hyper Fang", NULL), P("Furret", 15, 'C', 0, 100, "Foresight, Defense Curl, Quick Attack, Fury Swipes", NULL)
};

static const Entry c07_i[] = {
    I("TM37 Sandstorm", 5000, 20), I("Guard Spec.", 3000, 20), I("X Sp. Def", 2500, 10),
    I("Ultra Ball", 2000, 20), I("Lum Berry", 1500, 20), I("X Attack", 1000, 20),
    I("Great Ball", 750, 10), I("X Accuracy", 500, 20), I("Dire Hit", 100, 20),
    I("Poke Ball", 0, 100)
};


/* ---------- Hoenn Field ---------- */
static const Entry c08_p[] = {
    P("Skitty", 30, 'A', 7500, 50, "Attract, Assist, Charm, Faint Attack", NULL), P("Linoone", 30, 'A', 5000, 75, "Sand-Attack, Odor Sleuth, Mud Sport, Fury Swipes", NULL),
    P("Illumise", 25, 'B', 2000, 84, "Charm, Moonlight, Wish, Encore", NULL), P("Volbeat", 25, 'B', 2000, 84, "Moonlight, Quick Attack, Tail Glow, Signal Beam", NULL),
    P("Zigzagoon", 17, 'C', 0, 100, "Tail Whip, Headbutt, Sand-Attack, Odor Sleuth", NULL), P("Wurmple", 15, 'C', 0, 100, "Tackle, String Shot, Poison Sting, Bug Bite", NULL)
};

static const Entry c08_i[] = {
    I("Ganlon Berry", 8000, 5), I("Wacan Berry", 3500, 10), I("Passho Berry", 3000, 10),
    I("Occa Berry", 2500, 20), I("Qualot Berry", 2000, 20), I("Kelpsy Berry", 1500, 20),
    I("Pomeg Berry", 1000, 20), I("Nanab Berry", 500, 20), I("Bluk Berry", 250, 20),
    I("Razz Berry", 0, 100)
};


/* ---------- Warm Beach ---------- */
static const Entry c09_p[] = {
    P("Wailmer", 31, 'A', 7000, 50, "Water Pulse, Mist, Rest, Brine", NULL), P("Azurill", 20, 'A', 5000, 50, "Tail Whip, Bubble, Slam, Water Gun", NULL),
    P("Horsea", 20, 'B', 1500, 84, "Leer, Water Gun, Focus Energy, BubbleBeam", NULL), P("Carvanha", 26, 'B', 1500, 84, "Ice Fang, Screech, Swagger, Assurance", NULL),
    P("Goldeen", 22, 'C', 0, 100, "Water Sport, Supersonic, Horn Attack, Aqua Tail", NULL), P("Magikarp", 15, 'C', 0, 100, "Splash, Tackle", NULL)
};

static const Entry c09_i[] = {
    I("Liechi Berry", 8000, 5), I("Fire Stone", 5000, 5), I("Yellow Shard", 4900, 20),
    I("Blue Shard", 4000, 20), I("Heart Scale", 3000, 5), I("Big Pearl", 2500, 5),
    I("Revive", 2000, 40), I("Pearl", 1000, 10), I("Wepear Berry", 100, 20),
    I("Fresh Water", 0, 100)
};


/* ---------- Volcano Path ---------- */
static const Entry c10_p[] = {
    P("Slugma", 31, 'A', 5000, 70, "Ember, Recover, AncientPower, Amnesia", NULL), P("Meditite", 32, 'A', 5000, 60, "Feint, Calm Mind, Force Palm, Hi Jump Kick", NULL),
    P("Houndour", 27, 'B', 2000, 85, "Roar, Bite, Odor Sleuth, Beat Up", NULL), P("Rhyhorn", 25, 'B', 2000, 85, "Stomp, Fury Attack, Scary Face, Rock Blast", NULL),
    P("Ponyta", 19, 'C', 0, 100, "Tail Whip, Ember, Flame Wheel, Stomp", NULL), P("Geodude", 29, 'C', 0, 100, "Selfdestruct, Rollout, Rock Blast, Earthquake", NULL)
};

static const Entry c10_i[] = {
    I("Apicot Berry", 8000, 5), I("Sun Stone", 5500, 5), I("Moon Stone", 5000, 20),
    I("Flame Orb", 4000, 5), I("Lava Cookie", 3000, 5), I("Revive", 2000, 30),
    I("Pinap Berry", 1000, 20), I("Red Shard", 500, 20), I("Ice Heal", 100, 50),
    I("Potion", 0, 100)
};


/* ---------- Treehouse ---------- */
static const Entry c11_p[] = {
    P("Kecleon", 30, 'A', 5000, 30, "Feint, Psybeam, Shadow Sneak, Slash", NULL), P("Castform", 30, 'A', 5000, 30, "Rain Dance, Sunny Day, Hail, Weather Ball", NULL),
    P("Girafarig", 28, 'B', 1000, 85, "Agility, Psybeam, Baton Pass, Assurance", NULL), P("Stantler", 28, 'B', 1000, 85, "Hypnosis, Stomp, Confuse Ray, Calm Mind", NULL),
    P("Gloom", 14, 'C', 0, 100, "Absorb, Sweet Scent, Acid, PoisonPowder", NULL), P("Weepinbell", 13, 'C', 0, 100, "Vine Whip, Growth, Wrap, Sleep Powder", NULL)
};

static const Entry c11_i[] = {
    I("Salac Berry", 8000, 5), I("Calcium", 4500, 10), I("Max Elixir", 4000, 3),
    I("Max Ether", 3000, 5), I("Max Potion", 3500, 20), I("Ether", 2000, 5),
    I("Revival Herb", 1000, 20), I("Heal Powder", 500, 20), I("Energy Root", 100, 20),
    I("EnergyPowder", 0, 100)
};


/* ---------- Scary Cave ---------- */
static const Entry c12_p[] = {
    P("Marowak", 30, 'A', 5000, 45, "Bonemerang, Rage, False Swipe, Thrash", NULL), P("Tauros", 30, 'A', 5000, 45, "Pursuit, Rest, Payback, Zen Headbutt", NULL),
    P("Golbat", 33, 'B', 500, 65, "Wing Attack, Confuse Ray, Air Cutter, Mean Look", NULL), P("Natu", 24, 'B', 1000, 55, "Teleport, Miracle Eye, Me First, Confuse Ray", NULL),
    P("Machop", 13, 'C', 0, 100, "Leer, Focus Energy, Karate Chop, Bullet Punch", NULL), P("Gastly", 15, 'C', 0, 100, "Mean Look, Curse, Night Shade, Spite", NULL)
};

static const Entry c12_i[] = {
    I("Petaya Berry", 8000, 5), I("Iron", 4900, 5), I("Thick Club", 4500, 5),
    I("Dusk Ball", 4000, 20), I("Blue Shard", 3900, 20), I("Old Gateau", 3500, 5),
    I("Green Shard", 2000, 20), I("Yellow Shard", 1500, 20), I("Red Shard", 1000, 20),
    I("Repel", 0, 100)
};


/* ---------- Sinnoh Field ---------- */
static const Entry c13_p[] = {
    P("Mime Jr.", 29, 'A', 7000, 40, "Light Screen, Reflect, Psybeam, Substitute", NULL), P("Combee", 30, 'A', 7000, 45, "Sweet Scent, Gust, Bug Bite", NULL),
    P("Shinx", 33, 'B', 3000, 55, "Roar, Swagger, Thunder Fang, Crunch", NULL), P("Budew", 30, 'B', 3000, 55, "Water Sport, Stun Spore, Mega Drain, Worry Seed", NULL),
    P("Bidoof", 13, 'C', 0, 100, "Tackle, Growl, Defense Curl, Rollout", NULL), P("Kricketot", 15, 'C', 0, 100, "Growl, Bide, Bug Bite", NULL)
};

static const Entry c13_i[] = {
    I("Rare Candy", 5000, 10), I("Full Restore", 4000, 10), I("Max Potion", 3800, 20),
    I("Repeat Ball", 3000, 20), I("Timer Ball", 2500, 20), I("Revive", 2000, 20),
    I("Hyper Potion", 1500, 20), I("Full Heal", 1000, 20), I("Nest Ball", 500, 20),
    I("Super Potion", 0, 100)
};


/* ---------- Icy Mountain Rd. ---------- */
static const Entry c14_p[] = {
    P("Snover", 31, 'A', 10000, 50, "Wood Hammer, Mist, Ice Shard, Ingrain", NULL), P("Snorunt", 28, 'A', 10000, 50, "Icy Wind, Headbutt, Protect, Ice Fang", NULL),
    P("Sneasel", 28, 'B', 3000, 55, "Faint Attack, Crush Claw, Agility, Icy Wind", NULL), P("Bronzor", 20, 'B', 3000, 75, "Hypnosis, Imprison, Confuse Ray, Extrasensory", NULL),
    P("Swinub", 16, 'C', 0, 100, "Mud Sport, Powder Snow, Mud-Slap, Endure", NULL), P("Mareep", 15, 'C', 0, 100, "Tackle, Growl, ThunderShock, Thunder Wave", NULL)
};

static const Entry c14_i[] = {
    I("TM07 Hail", 6000, 20), I("Yache Berry", 5000, 10), I("Rindo Berry", 4500, 10),
    I("Icy Rock", 4000, 5), I("Smooth Rock", 3500, 5), I("Heat Rock", 3000, 5),
    I("Damp Rock", 2500, 5), I("Max Repel", 1000, 30), I("Full Heal", 100, 40),
    I("X Defend", 0, 100)
};


/* ---------- Big Forest ---------- */
static const Entry c15_p[] = {
    P("Tropius", 35, 'A', 6000, 50, "Stomp, Sweet Scent, Whirlwind, Magical Leaf", NULL), P("Bonsly", 30, 'A', 5000, 40, "Mimic, Block, Faint Attack, Rock Tomb", NULL),
    P("Tangela", 30, 'B', 1000, 55, "Vine Whip, Bind, Mega Drain, Stun Spore", NULL), P("Bibarel", 30, 'B', 1000, 55, "Water Gun, Headbutt, Hyper Fang, Yawn", NULL),
    P("Mareep", 19, 'C', 0, 100, "Growl, ThunderShock, Thunder Wave, Cotton Spore", NULL), P("Exeggcute", 17, 'C', 0, 100, "Hypnosis, Reflect, Leech Seed, Bullet Seed", NULL)
};

static const Entry c15_i[] = {
    I("Hondew Berry", 5000, 10), I("Qualot Berry", 4500, 10), I("Bluk Berry", 4000, 10),
    I("Durin Berry", 3500, 20), I("Big Mushroom", 3000, 50), I("Belue Berry", 2500, 20),
    I("Honey", 2000, 20), I("Tamato Berry", 1000, 20), I("Grepa Berry", 500, 20),
    I("TinyMushroom", 0, 100)
};


/* ---------- White Lake ---------- */
static const Entry c16_p[] = {
    P("Chingling", 22, 'A', 5000, 50, "Astonish, Recover, Uproar, Last Resort", NULL), P("Misdreavus", 32, 'A', 6000, 50, "Destiny Bond, Psybeam, Pain Split, Payback", NULL),
    P("Haunter", 25, 'B', 500, 55, "Night Shade, Confuse Ray, Sucker Punch, Shadow Punch", NULL), P("Buizel", 28, 'B', 1000, 65, "Pursuit, Swift, Aqua Jet, Baton Pass", NULL),
    P("Remoraid", 19, 'C', 0, 100, "Lock-On, Psybeam, Aurora Beam, BubbleBeam", NULL), P("Chinchou", 17, 'C', 0, 100, "Thunder Wave, Flail, Water Gun, Confuse Ray", NULL)
};

static const Entry c16_i[] = {
    I("TM68 Giga Impact", 10000, 1), I("Kebia Berry", 5000, 10), I("Chople Berry", 4500, 10),
    I("Watmel Berry", 4000, 20), I("Pamtre Berry", 3500, 20), I("Spelon Berry", 3000, 20),
    I("Nomel Berry", 2500, 20), I("Rabuta Berry", 2000, 20), I("Magost Berry", 1000, 20),
    I("Cornn Berry", 0, 100)
};


/* ---------- Stormy Beach ---------- */
static const Entry c17_p[] = {
    P("Finneon", 26, 'A', 4000, 30, "Rain Dance, Gust, Water Pulse, Captivate", NULL), P("Shellos (West)", 30, 'A', 5000, 55, "Mud Bomb, Mirror Coat, Rain Dance, Body Slam", NULL),
    P("Magikarp", 30, 'B', 500, 65, "Splash, Tackle, Flail, Bounce", NULL), P("Seel", 27, 'B', 1500, 65, "Encore, Rest, Aqua Ring, Aurora Beam", NULL),
    P("Psyduck", 22, 'C', 0, 100, "Ice Punch, Disable, Confusion, Yawn", NULL), P("Shellder", 20, 'C', 0, 100, "Supersonic, Icicle Spear, Protect, Leer", NULL)
};

static const Entry c17_i[] = {
    I("PP Up", 5000, 10), I("Payapa Berry", 4500, 10), I("Coba Berry", 4000, 10),
    I("Shuca Berry", 3500, 10), I("Tanga Berry", 3000, 10), I("Charti Berry", 2500, 10),
    I("Heal Ball", 2000, 20), I("Quick Ball", 1500, 20), I("Heart Scale", 800, 40),
    I("Fresh Water", 0, 100)
};


/* ---------- Resort ---------- */
static const Entry c18_p[] = {
    P("Pachirisu", 33, 'A', 8000, 45, "Flail, Sweet Kiss, Discharge, Super Fang", NULL), P("Pikachu", 30, 'A', 8000, 45, "Double Team, Slam, Thunderbolt, Feint", NULL),
    P("Jigglypuff", 30, 'B', 4000, 55, "Rollout, DoubleSlap, Rest, Body Slam", NULL), P("Clefairy", 31, 'B', 4000, 55, "Wake-Up Slap, Cosmic Power, Lucky Chant, Metronome", NULL),
    P("Marill", 25, 'C', 0, 100, "Water Gun, Rollout, BubbleBeam, Aqua Ring", NULL), P("Hoppip", 25, 'C', 0, 100, "Sleep Powder, Bullet Seed, Leech Seed, Mega Drain", NULL)
};

static const Entry c18_i[] = {
    I("Luxury Ball", 6000, 10), I("Poke Doll", 5000, 10), I("Fluffy Tail", 3000, 20),
    I("Moomoo Milk", 2500, 20), I("Honey", 2000, 5), I("Soda Pop", 1000, 20),
    I("Max Repel", 800, 5), I("Lemonade", 500, 5), I("Green Shard", 200, 20),
    I("Fresh Water", 0, 100)
};


/* ---------- Quiet Cave ---------- */
static const Entry c19_p[] = {
    P("Spiritomb", 31, 'A', 10000, 5, "Hypnosis, Dream Eater, Ominous Wind, Sucker Punch", NULL), P("Munchlax", 33, 'A', 10000, 15, "Screech, Stockpile, Swallow, Body Slam", NULL),
    P("Chingling", 26, 'B', 500, 45, "Astonish, Confusion, Uproar, Last Resort", NULL), P("Feebas", 30, 'B', 500, 20, "Splash, Tackle, Flail", NULL),
    P("Noctowl", 30, 'C', 0, 100, "Hypnosis, Reflect, Confusion, Take Down", NULL), P("Golbat", 33, 'C', 0, 100, "Wing Attack, Confuse Ray, Air Cutter, Mean Look", NULL)
};

static const Entry c19_i[] = {
    I("TM15 Hyper Beam", 10000, 1), I("Nugget", 5500, 5), I("TM10 Hidden Power", 5000, 20),
    I("Max Elixir", 4500, 5), I("Big Pearl", 3000, 10), I("Heart Scale", 2500, 30),
    I("Dusk Ball", 2000, 20), I("Stardust", 1000, 20), I("Pearl", 500, 20),
    I("Elixir", 0, 100)
};


/* ---------- Beyond the Sea ---------- */
static const Entry c20_p[] = {
    P("Staryu", 18, 'A', 5000, 20, "Water Gun, Rapid Spin, Recover, Light Screen", "Water Stone"), P("Octillery", 19, 'A', 5000, 5, "Psybeam, Aurora Beam, BubbleBeam, Signal Beam", "Focus Band"),
    P("Horsea", 15, 'B', 2500, 55, "SmokeScreen, Leer, Water Gun, Focus Energy", NULL), P("Corsola", 16, 'B', 2500, 55, "Harden, Bubble, Recover, Refresh", NULL),
    P("Remoraid", 14, 'C', 0, 100, "Water Gun, Lock-On, Psybeam, Aurora Beam", NULL), P("Chinchou", 12, 'C', 0, 100, "Supersonic, Thunder Wave, Flail, Water Gun", NULL)
};

static const Entry c20_i[] = {
    I("Chilan Berry", 5000, 20), I("Babiri Berry", 4500, 20), I("Colbur Berry", 4000, 20),
    I("Haban Berry", 3500, 20), I("Kasib Berry", 3000, 20), I("Kelpsy Berry", 2500, 20),
    I("Pamtre Berry", 2000, 20), I("Spelon Berry", 1500, 20), I("Pomeg Berry", 1000, 20),
    I("Stardust", 0, 100)
};


/* ---------- Night Sky's Edge ---------- */
static const Entry c21_p[] = {
    P("Clefairy", 8, 'A', 5000, 55, "Pound, Encore, Sing, Moonlight", NULL), P("Jigglypuff", 10, 'A', 5000, 55, "Sing, Defense Curl, Pound", NULL),
    P("Zubat", 9, 'B', 2500, 75, "Leech Life, Supersonic, Astonish", NULL), P("Hoothoot", 6, 'B', 2500, 75, "Tackle, Growl, Foresight, Hypnosis", NULL),
    P("Geodude", 5, 'C', 0, 100, "Tackle, Defense Curl, Mud Sport", NULL), P("Onix", 5, 'C', 0, 100, "Mud Sport, Tackle, Harden, Rock Throw", NULL)
};

static const Entry c21_i[] = {
    I("TM29 Psychic", 10000, 1), I("Moon Stone", 5000, 30), I("Rare Bone", 4000, 20),
    I("Star Piece", 3500, 20), I("Green Shard", 3000, 20), I("Yellow Shard", 2500, 20),
    I("Red Shard", 2000, 20), I("Blue Shard", 1500, 20), I("Pearl", 1000, 10),
    I("Stardust", 0, 100)
};


/* ---------- Yellow Forest ---------- */
static const Entry c22_p[] = {
    P("Pikachu", 15, 'A', 10000, 2, "Fly, Thunder, Growl, Tail Whip", "Shuca Berry"), P("Pikachu", 14, 'A', 9500, 3, "Surf, Thunderbolt, Thunder Wave, Quick Attack", "Lum Berry"),
    P("Pikachu", 13, 'B', 2000, 35, "Flail, Helping Hand, Shock Wave, Thunder Wave", "Leppa Berry"), P("Pikachu", 12, 'B', 5000, 8, "Volt Tackle, Fake Out, ThunderShock, Growl", "Sitrus Berry"),
    P("Pikachu", 10, 'C', 0, 100, "ThunderShock, Growl, Tail Whip, Thunder Wave", "TinyMushroom"), P("Pikachu", 10, 'C', 0, 100, "ThunderShock, Growl, Tail Whip", "Oran Berry")
};

static const Entry c22_i[] = {
    I("Light Ball", 7000, 3), I("Thunderstone", 6000, 5), I("Miracle Seed", 5000, 10),
    I("Big Root", 4000, 10), I("Aspear Berry", 1000, 40), I("Rawst Berry", 900, 40),
    I("Pecha Berry", 800, 50), I("Chesto Berry", 700, 50), I("Cheri Berry", 600, 50),
    I("Big Mushroom", 0, 100)
};


/* ---------- Rally ---------- */
static const Entry c23_p[] = {
    P("Chatot", 15, 'A', 1000, 25, "Peck, Growl, Mirror Move, Sing", NULL), P("Sableye", 15, 'A', 1000, 25, "Foresight, Night Shade, Astonish, Fury Swipes", NULL),
    P("Pikachu", 10, 'B', 500, 55, "ThunderShock, Growl, Tail Whip, Thunder Wave", NULL), P("Croagunk", 10, 'B', 500, 55, "Astonish, Mud-Slap, Poison Sting, Taunt", NULL),
    P("Buneary", 5, 'C', 0, 100, "Splash, Pound, Defense Curl, Foresight", NULL), P("Pachirisu", 5, 'C', 0, 100, "Growl, Bide, Quick Attack", NULL)
};

static const Entry c23_i[] = {
    I("Yellow Flute", 1000, 5), I("Max Revive", 900, 10), I("Elixir", 800, 5),
    I("Pearl", 700, 20), I("Max Repel", 500, 30), I("Super Potion", 300, 70),
    I("Escape Rope", 200, 40), I("Parlyz Heal", 150, 40), I("Antidote", 100, 40),
    I("Potion", 0, 100)
};


/* ---------- Sightseeing ---------- */
static const Entry c24_p[] = {
    P("Torchic", 10, 'A', 10000, 1, "Scratch, Growl, Focus Energy, Ember", NULL), P("Eevee", 10, 'A', 7000, 10, "Tail Whip, Tackle, Helping Hand, Sand-Attack", NULL),
    P("Pelipper", 15, 'B', 3000, 35, "Water Sport, Wing Attack, Supersonic, Water Gun", NULL), P("Poliwhirl", 15, 'B', 2000, 35, "Bubble, Hypnosis, Water Gun, DoubleSlap", NULL),
    P("Meowth", 10, 'C', 0, 100, "Scratch, Growl, Bite, Fake Out", NULL), P("Pikachu", 8, 'C', 0, 100, "ThunderShock, Growl, Tail Whip, Thunder Wave", NULL)
};

static const Entry c24_i[] = {
    I("Rare Candy", 5000, 10), I("Old Gateau", 4500, 10), I("Energy Root", 3500, 15),
    I("EnergyPowder", 3000, 15), I("Moomoo Milk", 2600, 30), I("Fresh Water", 2200, 30),
    I("Soda Pop", 1800, 35), I("Lemonade", 1400, 35), I("Lava Cookie", 1000, 50),
    I("Honey", 0, 100)
};


/* ---------- Winner's Path ---------- */
static const Entry c25_p[] = {
    P("Munchlax", 5, 'A', 8000, 5, "Metronome, Tackle, Defense Curl, Selfdestruct", "Leftovers"), P("Beldum", 5, 'A', 8000, 20, "Take Down, Zen Headbutt, Iron Head, Iron Defense", "Shuca Berry"),
    P("Horsea", 5, 'B', 3000, 55, "Bubble, SmokeScreen, Muddy Water", "Dragon Scale"), P("Duskull", 5, 'B', 3000, 55, "Leer, Night Shade, Imprison", "Reaper Cloth"),
    P("Magikarp", 5, 'C', 0, 100, "Splash, Bounce", "Wacan Berry"), P("Bronzor", 5, 'C', 0, 100, "Tackle, Confusion, Trick Room", "Occa Berry")
};

static const Entry c25_i[] = {
    I("Focus Sash", 10000, 3), I("Choice Scarf", 9000, 3), I("Choice Band", 8000, 3),
    I("Choice Specs", 7000, 3), I("Power Herb", 6000, 3), I("White Herb", 5000, 3),
    I("Sitrus Berry", 2000, 20), I("Lum Berry", 1000, 20), I("Persim Berry", 500, 50),
    I("Chesto Berry", 0, 100)
};


/* ---------- Amity Meadow ---------- */
static const Entry c26_p[] = {
    P("Elekid", 5, 'A', 5000, 20, "Quick Attack, Leer, ThunderPunch", "Tamato Berry"), P("Magby", 5, 'A', 5000, 20, "Smog, Leer, Fire Punch", "Kelpsy Berry"),
    P("Smoochum", 5, 'B', 2000, 55, "Pound, Lick, Ice Punch", "Hondew Berry"), P("Happiny", 5, 'B', 2000, 55, "Pound, Charm, Copycat, Heal Bell", "Pomeg Berry"),
    P("Igglybuff", 5, 'C', 0, 100, "Sing, Charm, Defense Curl, Wish", "Grepa Berry"), P("Cleffa", 5, 'C', 0, 100, "Pound, Charm, Encore, Metronome", "Qualot Berry")
};

static const Entry c26_i[] = {
    I("Electirizer", 2550, 5), I("Magmarizer", 2500, 5), I("Sun Stone", 2050, 10),
    I("Moon Stone", 2000, 10), I("Oval Stone", 1500, 10), I("Star Piece", 1000, 50),
    I("Moomoo Milk", 700, 50), I("Lemonade", 600, 60), I("Soda Pop", 500, 70),
    I("Fresh Water", 0, 100)
};


#define DATA(n, u, a, p, i) {n, u, a, p, COUNT(p), i, COUNT(i)}

/* Course names, order, unlock info and data from altissimo1.github.io
   (saved copy), cross-checked against Bulbapedia / Pokemon Database. */
static const Course courses[] = {
    DATA("Refreshing Field", "Default (0 watts)", "Fire, Bug, Flying", c00_p, c00_i),
    DATA("Noisy Forest", "Default", "Fire, Ice, Flying", c01_p, c01_i),
    DATA("Rugged Road", "50 watts", "Water, Fighting, Ground", c02_p, c02_i),
    DATA("Beautiful Beach", "200 watts", "Grass, Electric, Dragon", c03_p, c03_i),
    DATA("Suburban Area", "500 watts", "Fighting, Normal, Psychic", c04_p, c04_i),
    DATA("Dim Cave", "1,000 watts", "Water, Dark, Rock", c05_p, c05_i),
    DATA("Blue Lake", "2,000 watts", "Grass, Electric, Dragon", c06_p, c06_i),
    DATA("Town Outskirts", "3,000 watts", "Fighting, Ghost, Normal", c07_p, c07_i),
    DATA("Hoenn Field", "5,000 watts + National Dex", "Fire, Bug, Flying", c08_p, c08_i),
    DATA("Warm Beach", "7,500 watts + National Dex", "Grass, Electric, Dragon", c09_p, c09_i),
    DATA("Volcano Path", "10,000 watts + National Dex", "Water, Fighting, Rock", c10_p, c10_i),
    DATA("Treehouse", "15,000 watts + National Dex", "Fire, Ice, Flying", c11_p, c11_i),
    DATA("Scary Cave", "20,000 watts + National Dex", "Dark, Ghost, Rock", c12_p, c12_i),
    DATA("Sinnoh Field", "25,000 watts + National Dex", "Fire, Ice, Flying", c13_p, c13_i),
    DATA("Icy Mountain Rd.", "30,000 watts + National Dex", "Fire, Ice, Ground", c14_p, c14_i),
    DATA("Big Forest", "40,000 watts + National Dex", "Fire, Ice, Flying", c15_p, c15_i),
    DATA("White Lake", "50,000 watts + National Dex", "Grass, Electric, Dragon", c16_p, c16_i),
    DATA("Stormy Beach", "65,000 watts + National Dex", "Grass, Electric, Dragon", c17_p, c17_i),
    DATA("Resort", "80,000 watts + National Dex", "Fighting, Normal, Psychic", c18_p, c18_i),
    DATA("Quiet Cave", "100,000 watts + National Dex", "Dark, Psychic, Ghost", c19_p, c19_i),
    DATA("Beyond the Sea", "Trade for a foreign Pokemon via GTS", "Grass, Electric, Dragon", c20_p, c20_i),
    DATA("Night Sky's Edge", "Event: obtain a Jirachi", "Water, Fighting, Ground", c21_p, c21_i),
    DATA("Yellow Forest", "Past Wi-Fi event", "Ground, Electric, Grass", c22_p, c22_i),
    DATA("Rally", "Past Nintendo event", "Ground, Psychic, Ice", c23_p, c23_i),
    DATA("Sightseeing", "Past Nintendo event", "Water, Electric, Fighting", c24_p, c24_i),
    DATA("Winner's Path", "Past event", "Dark, Electric, Fighting", c25_p, c25_i),
    DATA("Amity Meadow", "Past event", "Fighting, Ground, Fire", c26_p, c26_i)
};


#define NUM_COURSES ((int)(sizeof(courses) / sizeof(courses[0])))
#define SAVE_ROOT "sdmc:"
#define SAVE_DIR  SAVE_ROOT "/3ds/pokewalker"

static int theme = 0;
           /* 0 dark, 1 light */
static int bigText = 0;
static unsigned char *svGen = NULL, *svSto = NULL;

static int infoOpen = 0;
   /* first launch: asks whether to import the cartridge save automatically */
static int homeOpen = 0, homeRow = 0, menuHome = 0;

static int dxOpen = 0;
                                /* standalone Pokedex */
static void drawDexTop(void), drawDexBottom(void), dexInput(u32 down, u32 rep);

static float curScrW = 400;


/* D-pad auto-repeat so long lists are quick to scroll. Returns the
   direction keys that should act this frame. */
static u32 repeatKeys(u32 down, u32 held) {
    static int cnt = 0;
    static u32 last = 0;
    const u32 mask = KEY_UP | KEY_DOWN | KEY_LEFT | KEY_RIGHT;
    u32 h = held & mask;
    if (h != last) { last = h; cnt = 0; return down & mask; }
    if (!h) { cnt = 0; return 0; }
    cnt++;
    if (cnt >= 18 && ((cnt - 18) % 4) == 0) return h;
    return 0;
}
#define Z_PANEL 0.20f
#define Z_ROW   0.30f
#define Z_MARK  0.45f
#define Z_FG    0.50f

static C3D_RenderTarget *topT, *botT;

static C2D_TextBuf tbuf;


static u32 cBg, cBg2, cPanel, cRow, cSel, cCursor, cRed, cRed2, cText, cDim,
           cGA, cGB, cGC, cGreen, cCyan, cGold, cDark, cLock, cOn, cInk, cHere;


#define RGB(r, g, b) C2D_Color32((r), (g), (b), 0xff)
static void initColors(void) {
    cOn  = RGB(0xf8, 0xf8, 0xf8);      /* text on red / green fills */
    cInk = RGB(0x14, 0x16, 0x1f);
    if (theme) {
        cBg     = RGB(0xe9, 0xec, 0xf3);
        cBg2    = RGB(0xdf, 0xe3, 0xed);
        cPanel  = RGB(0xd2, 0xd7, 0xe4);
        cRow    = RGB(0xc4, 0xcb, 0xdc);
        cSel    = RGB(0x9f, 0xd8, 0xb8);
        cCursor = RGB(0xa9, 0xbb, 0xe8);
        cText   = RGB(0x1b, 0x1e, 0x2a);
        cDim    = RGB(0x58, 0x60, 0x78);
        cGA     = RGB(0xc0, 0x2f, 0x2f);
        cGB     = RGB(0xa8, 0x6f, 0x00);
        cGC     = RGB(0x1d, 0x86, 0x50);
        cGreen  = RGB(0x2a, 0x9d, 0x63);
        cCyan   = RGB(0x0b, 0x6a, 0xa3);
        cGold   = RGB(0x8a, 0x5f, 0x00);
        cDark   = RGB(0xb4, 0xbb, 0xcf);
        cLock   = RGB(0xb0, 0x3c, 0x3c);
        cHere   = RGB(0xf0, 0xd9, 0x8c);     /* the course you are visiting now */
    } else {
        cBg     = RGB(0x1b, 0x1e, 0x2a);
        cBg2    = RGB(0x22, 0x26, 0x36);
        cPanel  = RGB(0x25, 0x29, 0x3a);
        cRow    = RGB(0x2d, 0x32, 0x46);
        cSel    = RGB(0x3b, 0x6e, 0x5a);
        cCursor = RGB(0x4a, 0x5c, 0x96);
        cText   = RGB(0xf2, 0xf2, 0xf2);
        cDim    = RGB(0x80, 0x87, 0x9c);
        cGA     = RGB(0xff, 0x6b, 0x6b);
        cGB     = RGB(0xff, 0xd1, 0x66);
        cGC     = RGB(0x6b, 0xd4, 0x9a);
        cGreen  = RGB(0x3c, 0xb3, 0x71);
        cCyan   = RGB(0x5a, 0xc8, 0xfa);
        cGold   = RGB(0xff, 0xd7, 0x5e);
        cDark   = RGB(0x14, 0x16, 0x1f);
        cLock   = RGB(0xc2, 0x6a, 0x6a);   /* locked course / nothing unlocked has it */
        cHere   = RGB(0x6b, 0x55, 0x1f);   /* the course you are visiting now */
    }
    cRed  = RGB(0xd8, 0x2f, 0x3f);
    cRed2 = RGB(0x8e, 0x1c, 0x2b);
}


/* ---------- text ---------- */
/* align: 0 left, 1 right (x is the right edge), 2 centered.
   maxw > 0 shrinks the text so it never gets wider than maxw. */
static float txZ = Z_FG;
                            /* depth of the text being drawn (raised for text on top of a Z_TOP panel) */
static void tx(int align, float x, float y, float s, float maxw, u32 col, const char *fmt, ...) {
    char b[200];
    va_list ap;
    va_start(ap, fmt);
    vsnprintf(b, sizeof(b), fmt, ap);
    va_end(ap);
    C2D_Text t;
    C2D_TextParse(&t, tbuf, b);
    C2D_TextOptimize(&t);
    float w, h;
    if (col == cText && y < 21) col = cOn;          /* header bars are red in both themes */
    s *= bigText ? 1.28f : 1.12f;                   /* everything is a little larger than the base sizes */
    C2D_TextGetDimensions(&t, s, s, &w, &h);
    float lim = maxw;
    {                                                 /* larger text must still fit its screen */
        float room = (align == 1) ? x : (align == 2) ? 2 * (x < curScrW - x ? x : curScrW - x) : curScrW - x;
        room -= 3;
        if (room < 8) room = 8;
        if (lim <= 0 || room < lim) lim = room;
    }
    if (lim > 0 && w > lim) { s = s * lim / w; w = lim; }
    if (align == 1) x -= w;
    else if (align == 2) x -= w / 2;
    C2D_DrawText(&t, C2D_WithColor, x, y, txZ, s, s, col);
}

#define T(x, y, s, col, ...)        tx(0, (x), (y), (s), 0, (col), __VA_ARGS__)
#define TR(x, y, s, col, ...)       tx(1, (x), (y), (s), 0, (col), __VA_ARGS__)
#define TC(x, y, s, col, ...)       tx(2, (x), (y), (s), 0, (col), __VA_ARGS__)
#define TF(x, y, s, mw, col, ...)   tx(0, (x), (y), (s), (mw), (col), __VA_ARGS__)
#define TRF(x, y, s, mw, col, ...)  tx(1, (x), (y), (s), (mw), (col), __VA_ARGS__)


static const char *dexNameOf(int sp);

static void headerBar(float h) {
    C2D_DrawRectangle(0, 0, Z_PANEL, 400, h, cRed, cRed, cRed2, cRed2);
}
#define HG_DEX       0x12B8      /* Pokedex: u32 magic, then the caught flags (0x40 bytes) */

static unsigned long rd32(const unsigned char *p) {
    return (unsigned long)p[0] | ((unsigned long)p[1] << 8) | ((unsigned long)p[2] << 16) | ((unsigned long)p[3] << 24);
}

static unsigned rd16(const unsigned char *p) { return (unsigned)p[0] | ((unsigned)p[1] << 8); }

/* English names of every Generation 1-4 species */
static const char *const speciesNames[493] = {
    "Bulbasaur", "Ivysaur", "Venusaur", "Charmander", "Charmeleon", "Charizard",
    "Squirtle", "Wartortle", "Blastoise", "Caterpie", "Metapod", "Butterfree",
    "Weedle", "Kakuna", "Beedrill", "Pidgey", "Pidgeotto", "Pidgeot",
    "Rattata", "Raticate", "Spearow", "Fearow", "Ekans", "Arbok",
    "Pikachu", "Raichu", "Sandshrew", "Sandslash", "Nidoran (F)", "Nidorina",
    "Nidoqueen", "Nidoran (M)", "Nidorino", "Nidoking", "Clefairy", "Clefable",
    "Vulpix", "Ninetales", "Jigglypuff", "Wigglytuff", "Zubat", "Golbat",
    "Oddish", "Gloom", "Vileplume", "Paras", "Parasect", "Venonat",
    "Venomoth", "Diglett", "Dugtrio", "Meowth", "Persian", "Psyduck",
    "Golduck", "Mankey", "Primeape", "Growlithe", "Arcanine", "Poliwag",
    "Poliwhirl", "Poliwrath", "Abra", "Kadabra", "Alakazam", "Machop",
    "Machoke", "Machamp", "Bellsprout", "Weepinbell", "Victreebel", "Tentacool",
    "Tentacruel", "Geodude", "Graveler", "Golem", "Ponyta", "Rapidash",
    "Slowpoke", "Slowbro", "Magnemite", "Magneton", "Farfetch'd", "Doduo",
    "Dodrio", "Seel", "Dewgong", "Grimer", "Muk", "Shellder",
    "Cloyster", "Gastly", "Haunter", "Gengar", "Onix", "Drowzee",
    "Hypno", "Krabby", "Kingler", "Voltorb", "Electrode", "Exeggcute",
    "Exeggutor", "Cubone", "Marowak", "Hitmonlee", "Hitmonchan", "Lickitung",
    "Koffing", "Weezing", "Rhyhorn", "Rhydon", "Chansey", "Tangela",
    "Kangaskhan", "Horsea", "Seadra", "Goldeen", "Seaking", "Staryu",
    "Starmie", "Mr. Mime", "Scyther", "Jynx", "Electabuzz", "Magmar",
    "Pinsir", "Tauros", "Magikarp", "Gyarados", "Lapras", "Ditto",
    "Eevee", "Vaporeon", "Jolteon", "Flareon", "Porygon", "Omanyte",
    "Omastar", "Kabuto", "Kabutops", "Aerodactyl", "Snorlax", "Articuno",
    "Zapdos", "Moltres", "Dratini", "Dragonair", "Dragonite", "Mewtwo",
    "Mew", "Chikorita", "Bayleef", "Meganium", "Cyndaquil", "Quilava",
    "Typhlosion", "Totodile", "Croconaw", "Feraligatr", "Sentret", "Furret",
    "Hoothoot", "Noctowl", "Ledyba", "Ledian", "Spinarak", "Ariados",
    "Crobat", "Chinchou", "Lanturn", "Pichu", "Cleffa", "Igglybuff",
    "Togepi", "Togetic", "Natu", "Xatu", "Mareep", "Flaaffy",
    "Ampharos", "Bellossom", "Marill", "Azumarill", "Sudowoodo", "Politoed",
    "Hoppip", "Skiploom", "Jumpluff", "Aipom", "Sunkern", "Sunflora",
    "Yanma", "Wooper", "Quagsire", "Espeon", "Umbreon", "Murkrow",
    "Slowking", "Misdreavus", "Unown", "Wobbuffet", "Girafarig", "Pineco",
    "Forretress", "Dunsparce", "Gligar", "Steelix", "Snubbull", "Granbull",
    "Qwilfish", "Scizor", "Shuckle", "Heracross", "Sneasel", "Teddiursa",
    "Ursaring", "Slugma", "Magcargo", "Swinub", "Piloswine", "Corsola",
    "Remoraid", "Octillery", "Delibird", "Mantine", "Skarmory", "Houndour",
    "Houndoom", "Kingdra", "Phanpy", "Donphan", "Porygon2", "Stantler",
    "Smeargle", "Tyrogue", "Hitmontop", "Smoochum", "Elekid", "Magby",
    "Miltank", "Blissey", "Raikou", "Entei", "Suicune", "Larvitar",
    "Pupitar", "Tyranitar", "Lugia", "Ho-Oh", "Celebi", "Treecko",
    "Grovyle", "Sceptile", "Torchic", "Combusken", "Blaziken", "Mudkip",
    "Marshtomp", "Swampert", "Poochyena", "Mightyena", "Zigzagoon", "Linoone",
    "Wurmple", "Silcoon", "Beautifly", "Cascoon", "Dustox", "Lotad",
    "Lombre", "Ludicolo", "Seedot", "Nuzleaf", "Shiftry", "Taillow",
    "Swellow", "Wingull", "Pelipper", "Ralts", "Kirlia", "Gardevoir",
    "Surskit", "Masquerain", "Shroomish", "Breloom", "Slakoth", "Vigoroth",
    "Slaking", "Nincada", "Ninjask", "Shedinja", "Whismur", "Loudred",
    "Exploud", "Makuhita", "Hariyama", "Azurill", "Nosepass", "Skitty",
    "Delcatty", "Sableye", "Mawile", "Aron", "Lairon", "Aggron",
    "Meditite", "Medicham", "Electrike", "Manectric", "Plusle", "Minun",
    "Volbeat", "Illumise", "Roselia", "Gulpin", "Swalot", "Carvanha",
    "Sharpedo", "Wailmer", "Wailord", "Numel", "Camerupt", "Torkoal",
    "Spoink", "Grumpig", "Spinda", "Trapinch", "Vibrava", "Flygon",
    "Cacnea", "Cacturne", "Swablu", "Altaria", "Zangoose", "Seviper",
    "Lunatone", "Solrock", "Barboach", "Whiscash", "Corphish", "Crawdaunt",
    "Baltoy", "Claydol", "Lileep", "Cradily", "Anorith", "Armaldo",
    "Feebas", "Milotic", "Castform", "Kecleon", "Shuppet", "Banette",
    "Duskull", "Dusclops", "Tropius", "Chimecho", "Absol", "Wynaut",
    "Snorunt", "Glalie", "Spheal", "Sealeo", "Walrein", "Clamperl",
    "Huntail", "Gorebyss", "Relicanth", "Luvdisc", "Bagon", "Shelgon",
    "Salamence", "Beldum", "Metang", "Metagross", "Regirock", "Regice",
    "Registeel", "Latias", "Latios", "Kyogre", "Groudon", "Rayquaza",
    "Jirachi", "Deoxys", "Turtwig", "Grotle", "Torterra", "Chimchar",
    "Monferno", "Infernape", "Piplup", "Prinplup", "Empoleon", "Starly",
    "Staravia", "Staraptor", "Bidoof", "Bibarel", "Kricketot", "Kricketune",
    "Shinx", "Luxio", "Luxray", "Budew", "Roserade", "Cranidos",
    "Rampardos", "Shieldon", "Bastiodon", "Burmy", "Wormadam", "Mothim",
    "Combee", "Vespiquen", "Pachirisu", "Buizel", "Floatzel", "Cherubi",
    "Cherrim", "Shellos", "Gastrodon", "Ambipom", "Drifloon", "Drifblim",
    "Buneary", "Lopunny", "Mismagius", "Honchkrow", "Glameow", "Purugly",
    "Chingling", "Stunky", "Skuntank", "Bronzor", "Bronzong", "Bonsly",
    "Mime Jr.", "Happiny", "Chatot", "Spiritomb", "Gible", "Gabite",
    "Garchomp", "Munchlax", "Riolu", "Lucario", "Hippopotas", "Hippowdon",
    "Skorupi", "Drapion", "Croagunk", "Toxicroak", "Carnivine", "Finneon",
    "Lumineon", "Mantyke", "Snover", "Abomasnow", "Weavile", "Magnezone",
    "Lickilicky", "Rhyperior", "Tangrowth", "Electivire", "Magmortar", "Togekiss",
    "Yanmega", "Leafeon", "Glaceon", "Gliscor", "Mamoswine", "Porygon-Z",
    "Gallade", "Probopass", "Dusknoir", "Froslass", "Rotom", "Uxie",
    "Mesprit", "Azelf", "Dialga", "Palkia", "Heatran", "Regigigas",
    "Giratina", "Cresselia", "Phione", "Manaphy", "Darkrai", "Shaymin",
    "Arceus",
};

static const char *dexNameOf(int sp) {
    return (sp >= 1 && sp <= 493) ? speciesNames[sp - 1] : NULL;
}

static const char *const moveNames[468] = {
    "---", "Pound", "Karate Chop", "Double Slap", "Comet Punch", "Mega Punch",
    "Pay Day", "Fire Punch", "Ice Punch", "Thunder Punch", "Scratch", "Vise Grip",
    "Guillotine", "Razor Wind", "Swords Dance", "Cut", "Gust", "Wing Attack",
    "Whirlwind", "Fly", "Bind", "Slam", "Vine Whip", "Stomp",
    "Double Kick", "Mega Kick", "Jump Kick", "Rolling Kick", "Sand Attack", "Headbutt",
    "Horn Attack", "Fury Attack", "Horn Drill", "Tackle", "Body Slam", "Wrap",
    "Take Down", "Thrash", "Double-Edge", "Tail Whip", "Poison Sting", "Twineedle",
    "Pin Missile", "Leer", "Bite", "Growl", "Roar", "Sing",
    "Supersonic", "Sonic Boom", "Disable", "Acid", "Ember", "Flamethrower",
    "Mist", "Water Gun", "Hydro Pump", "Surf", "Ice Beam", "Blizzard",
    "Psybeam", "Bubble Beam", "Aurora Beam", "Hyper Beam", "Peck", "Drill Peck",
    "Submission", "Low Kick", "Counter", "Seismic Toss", "Strength", "Absorb",
    "Mega Drain", "Leech Seed", "Growth", "Razor Leaf", "Solar Beam", "Poison Powder",
    "Stun Spore", "Sleep Powder", "Petal Dance", "String Shot", "Dragon Rage", "Fire Spin",
    "Thunder Shock", "Thunderbolt", "Thunder Wave", "Thunder", "Rock Throw", "Earthquake",
    "Fissure", "Dig", "Toxic", "Confusion", "Psychic", "Hypnosis",
    "Meditate", "Agility", "Quick Attack", "Rage", "Teleport", "Night Shade",
    "Mimic", "Screech", "Double Team", "Recover", "Harden", "Minimize",
    "Smokescreen", "Confuse Ray", "Withdraw", "Defense Curl", "Barrier", "Light Screen",
    "Haze", "Reflect", "Focus Energy", "Bide", "Metronome", "Mirror Move",
    "Self-Destruct", "Egg Bomb", "Lick", "Smog", "Sludge", "Bone Club",
    "Fire Blast", "Waterfall", "Clamp", "Swift", "Skull Bash", "Spike Cannon",
    "Constrict", "Amnesia", "Kinesis", "Soft-Boiled", "High Jump Kick", "Glare",
    "Dream Eater", "Poison Gas", "Barrage", "Leech Life", "Lovely Kiss", "Sky Attack",
    "Transform", "Bubble", "Dizzy Punch", "Spore", "Flash", "Psywave",
    "Splash", "Acid Armor", "Crabhammer", "Explosion", "Fury Swipes", "Bonemerang",
    "Rest", "Rock Slide", "Hyper Fang", "Sharpen", "Conversion", "Tri Attack",
    "Super Fang", "Slash", "Substitute", "Struggle", "Sketch", "Triple Kick",
    "Thief", "Spider Web", "Mind Reader", "Nightmare", "Flame Wheel", "Snore",
    "Curse", "Flail", "Conversion 2", "Aeroblast", "Cotton Spore", "Reversal",
    "Spite", "Powder Snow", "Protect", "Mach Punch", "Scary Face", "Feint Attack",
    "Sweet Kiss", "Belly Drum", "Sludge Bomb", "Mud-Slap", "Octazooka", "Spikes",
    "Zap Cannon", "Foresight", "Destiny Bond", "Perish Song", "Icy Wind", "Detect",
    "Bone Rush", "Lock-On", "Outrage", "Sandstorm", "Giga Drain", "Endure",
    "Charm", "Rollout", "False Swipe", "Swagger", "Milk Drink", "Spark",
    "Fury Cutter", "Steel Wing", "Mean Look", "Attract", "Sleep Talk", "Heal Bell",
    "Return", "Present", "Frustration", "Safeguard", "Pain Split", "Sacred Fire",
    "Magnitude", "Dynamic Punch", "Megahorn", "Dragon Breath", "Baton Pass", "Encore",
    "Pursuit", "Rapid Spin", "Sweet Scent", "Iron Tail", "Metal Claw", "Vital Throw",
    "Morning Sun", "Synthesis", "Moonlight", "Hidden Power", "Cross Chop", "Twister",
    "Rain Dance", "Sunny Day", "Crunch", "Mirror Coat", "Psych Up", "Extreme Speed",
    "Ancient Power", "Shadow Ball", "Future Sight", "Rock Smash", "Whirlpool", "Beat Up",
    "Fake Out", "Uproar", "Stockpile", "Spit Up", "Swallow", "Heat Wave",
    "Hail", "Torment", "Flatter", "Will-O-Wisp", "Memento", "Facade",
    "Focus Punch", "Smelling Salts", "Follow Me", "Nature Power", "Charge", "Taunt",
    "Helping Hand", "Trick", "Role Play", "Wish", "Assist", "Ingrain",
    "Superpower", "Magic Coat", "Recycle", "Revenge", "Brick Break", "Yawn",
    "Knock Off", "Endeavor", "Eruption", "Skill Swap", "Imprison", "Refresh",
    "Grudge", "Snatch", "Secret Power", "Dive", "Arm Thrust", "Camouflage",
    "Tail Glow", "Luster Purge", "Mist Ball", "Feather Dance", "Teeter Dance", "Blaze Kick",
    "Mud Sport", "Ice Ball", "Needle Arm", "Slack Off", "Hyper Voice", "Poison Fang",
    "Crush Claw", "Blast Burn", "Hydro Cannon", "Meteor Mash", "Astonish", "Weather Ball",
    "Aromatherapy", "Fake Tears", "Air Cutter", "Overheat", "Odor Sleuth", "Rock Tomb",
    "Silver Wind", "Metal Sound", "Grass Whistle", "Tickle", "Cosmic Power", "Water Spout",
    "Signal Beam", "Shadow Punch", "Extrasensory", "Sky Uppercut", "Sand Tomb", "Sheer Cold",
    "Muddy Water", "Bullet Seed", "Aerial Ace", "Icicle Spear", "Iron Defense", "Block",
    "Howl", "Dragon Claw", "Frenzy Plant", "Bulk Up", "Bounce", "Mud Shot",
    "Poison Tail", "Covet", "Volt Tackle", "Magical Leaf", "Water Sport", "Calm Mind",
    "Leaf Blade", "Dragon Dance", "Rock Blast", "Shock Wave", "Water Pulse", "Doom Desire",
    "Psycho Boost", "Roost", "Gravity", "Miracle Eye", "Wake-Up Slap", "Hammer Arm",
    "Gyro Ball", "Healing Wish", "Brine", "Natural Gift", "Feint", "Pluck",
    "Tailwind", "Acupressure", "Metal Burst", "U-turn", "Close Combat", "Payback",
    "Assurance", "Embargo", "Fling", "Psycho Shift", "Trump Card", "Heal Block",
    "Wring Out", "Power Trick", "Gastro Acid", "Lucky Chant", "Me First", "Copycat",
    "Power Swap", "Guard Swap", "Punishment", "Last Resort", "Worry Seed", "Sucker Punch",
    "Toxic Spikes", "Heart Swap", "Aqua Ring", "Magnet Rise", "Flare Blitz", "Force Palm",
    "Aura Sphere", "Rock Polish", "Poison Jab", "Dark Pulse", "Night Slash", "Aqua Tail",
    "Seed Bomb", "Air Slash", "X-Scissor", "Bug Buzz", "Dragon Pulse", "Dragon Rush",
    "Power Gem", "Drain Punch", "Vacuum Wave", "Focus Blast", "Energy Ball", "Brave Bird",
    "Earth Power", "Switcheroo", "Giga Impact", "Nasty Plot", "Bullet Punch", "Avalanche",
    "Ice Shard", "Shadow Claw", "Thunder Fang", "Ice Fang", "Fire Fang", "Shadow Sneak",
    "Mud Bomb", "Psycho Cut", "Zen Headbutt", "Mirror Shot", "Flash Cannon", "Rock Climb",
    "Defog", "Trick Room", "Draco Meteor", "Discharge", "Lava Plume", "Leaf Storm",
    "Power Whip", "Rock Wrecker", "Cross Poison", "Gunk Shot", "Iron Head", "Magnet Bomb",
    "Stone Edge", "Captivate", "Stealth Rock", "Grass Knot", "Chatter", "Judgment",
    "Bug Bite", "Charge Beam", "Wood Hammer", "Aqua Jet", "Attack Order", "Defend Order",
    "Heal Order", "Head Smash", "Double Hit", "Roar of Time", "Spacial Rend", "Lunar Dance",
    "Crush Grip", "Magma Storm", "Dark Void", "Seed Flare", "Ominous Wind", "Shadow Force",
};
static int svBoxOk = 0;


static const char *const abilityNames[319] = {
    "",
    "Stench",
    "Drizzle",
    "Speed Boost",
    "Battle Armor",
    "Sturdy",
    "Damp",
    "Limber",
    "Sand Veil",
    "Static",
    "Volt Absorb",
    "Water Absorb",
    "Oblivious",
    "Cloud Nine",
    "Compound Eyes",
    "Insomnia",
    "Color Change",
    "Immunity",
    "Flash Fire",
    "Shield Dust",
    "Own Tempo",
    "Suction Cups",
    "Intimidate",
    "Shadow Tag",
    "Rough Skin",
    "Wonder Guard",
    "Levitate",
    "Effect Spore",
    "Synchronize",
    "Clear Body",
    "Natural Cure",
    "Lightning Rod",
    "Serene Grace",
    "Swift Swim",
    "Chlorophyll",
    "Illuminate",
    "Trace",
    "Huge Power",
    "Poison Point",
    "Inner Focus",
    "Magma Armor",
    "Water Veil",
    "Magnet Pull",
    "Soundproof",
    "Rain Dish",
    "Sand Stream",
    "Pressure",
    "Thick Fat",
    "Early Bird",
    "Flame Body",
    "Run Away",
    "Keen Eye",
    "Hyper Cutter",
    "Pickup",
    "Truant",
    "Hustle",
    "Cute Charm",
    "Plus",
    "Minus",
    "Forecast",
    "Sticky Hold",
    "Shed Skin",
    "Guts",
    "Marvel Scale",
    "Liquid Ooze",
    "Overgrow",
    "Blaze",
    "Torrent",
    "Swarm",
    "Rock Head",
    "Drought",
    "Arena Trap",
    "Vital Spirit",
    "White Smoke",
    "Pure Power",
    "Shell Armor",
    "Air Lock",
    "Tangled Feet",
    "Motor Drive",
    "Rivalry",
    "Steadfast",
    "Snow Cloak",
    "Gluttony",
    "Anger Point",
    "Unburden",
    "Heatproof",
    "Simple",
    "Dry Skin",
    "Download",
    "Iron Fist",
    "Poison Heal",
    "Adaptability",
    "Skill Link",
    "Hydration",
    "Solar Power",
    "Quick Feet",
    "Normalize",
    "Sniper",
    "Magic Guard",
    "No Guard",
    "Stall",
    "Technician",
    "Leaf Guard",
    "Klutz",
    "Mold Breaker",
    "Super Luck",
    "Aftermath",
    "Anticipation",
    "Forewarn",
    "Unaware",
    "Tinted Lens",
    "Filter",
    "Slow Start",
    "Scrappy",
    "Storm Drain",
    "Ice Body",
    "Solid Rock",
    "Snow Warning",
    "Honey Gather",
    "Frisk",
    "Reckless",
    "Multitype",
    "Flower Gift",
    "Bad Dreams",
    "Pickpocket",
    "Sheer Force",
    "Contrary",
    "Unnerve",
    "Defiant",
    "Defeatist",
    "Cursed Body",
    "Healer",
    "Friend Guard",
    "Weak Armor",
    "Heavy Metal",
    "Light Metal",
    "Multiscale",
    "Toxic Boost",
    "Flare Boost",
    "Harvest",
    "Telepathy",
    "Moody",
    "Overcoat",
    "Poison Touch",
    "Regenerator",
    "Big Pecks",
    "Sand Rush",
    "Wonder Skin",
    "Analytic",
    "Illusion",
    "Imposter",
    "Infiltrator",
    "Mummy",
    "Moxie",
    "Justified",
    "Rattled",
    "Magic Bounce",
    "Sap Sipper",
    "Prankster",
    "Sand Force",
    "Iron Barbs",
    "Zen Mode",
    "Victory Star",
    "Turboblaze",
    "Teravolt",
    "Aroma Veil",
    "Flower Veil",
    "Cheek Pouch",
    "Protean",
    "Fur Coat",
    "Magician",
    "Bulletproof",
    "Competitive",
    "Strong Jaw",
    "Refrigerate",
    "Sweet Veil",
    "Stance Change",
    "Gale Wings",
    "Mega Launcher",
    "Grass Pelt",
    "Symbiosis",
    "Tough Claws",
    "Pixilate",
    "Gooey",
    "Aerilate",
    "Parental Bond",
    "Dark Aura",
    "Fairy Aura",
    "Aura Break",
    "Primordial Sea",
    "Desolate Land",
    "Delta Stream",
    "Stamina",
    "Wimp Out",
    "Emergency Exit",
    "Water Compaction",
    "Merciless",
    "Shields Down",
    "Stakeout",
    "Water Bubble",
    "Steelworker",
    "Berserk",
    "Slush Rush",
    "Long Reach",
    "Liquid Voice",
    "Triage",
    "Galvanize",
    "Surge Surfer",
    "Schooling",
    "Disguise",
    "Battle Bond",
    "Power Construct",
    "Corrosion",
    "Comatose",
    "Queenly Majesty",
    "Innards Out",
    "Dancer",
    "Battery",
    "Fluffy",
    "Dazzling",
    "Soul-Heart",
    "Tangling Hair",
    "Receiver",
    "Power of Alchemy",
    "Beast Boost",
    "RKS System",
    "Electric Surge",
    "Psychic Surge",
    "Misty Surge",
    "Grassy Surge",
    "Full Metal Body",
    "Shadow Shield",
    "Prism Armor",
    "Neuroforce",
    "Intrepid Sword",
    "Dauntless Shield",
    "Libero",
    "Ball Fetch",
    "Cotton Down",
    "Propeller Tail",
    "Mirror Armor",
    "Gulp Missile",
    "Stalwart",
    "Steam Engine",
    "Punk Rock",
    "Sand Spit",
    "Ice Scales",
    "Ripen",
    "Ice Face",
    "Power Spot",
    "Mimicry",
    "Screen Cleaner",
    "Steely Spirit",
    "Perish Body",
    "Wandering Spirit",
    "Gorilla Tactics",
    "Neutralizing Gas",
    "Pastel Veil",
    "Hunger Switch",
    "Quick Draw",
    "Unseen Fist",
    "Curious Medicine",
    "Transistor",
    "Dragons Maw",
    "Chilling Neigh",
    "Grim Neigh",
    "As One",
    "As One",
    "Lingering Aroma",
    "Seed Sower",
    "Thermal Exchange",
    "Anger Shell",
    "Purifying Salt",
    "Well-Baked Body",
    "Wind Rider",
    "Guard Dog",
    "Rocky Payload",
    "Wind Power",
    "Zero to Hero",
    "Commander",
    "Electromorphosis",
    "Protosynthesis",
    "Quark Drive",
    "Good as Gold",
    "Vessel of Ruin",
    "Sword of Ruin",
    "Tablets of Ruin",
    "Beads of Ruin",
    "Orichalcum Pulse",
    "Hadron Engine",
    "Opportunist",
    "Cud Chew",
    "Sharpness",
    "Supreme Overlord",
    "Costar",
    "Toxic Debris",
    "Armor Tail",
    "Earth Eater",
    "Mycelium Might",
    "Hospitality",
    "Minds Eye",
    "Embody Aspect",
    "Embody Aspect",
    "Embody Aspect",
    "Embody Aspect",
    "Toxic Chain",
    "Supersweet Syrup",
    "Tera Shift",
    "Tera Shell",
    "Teraform Zero",
    "Poison Puppeteer",
    "Piercing Drill",
    "Dragonize",
    "Eelevate",
    "Mega Sol",
    "Fire Mane",
    "Spicy Spray",
    "Aura Guard",
    "Special Order"
};


/* --- Pokemon (PK4) --- */
typedef struct {
    int species, item, level, hp, maxhp, egg, shiny, ok;
    unsigned long exp, pid;
    int moves[4];
    char nick[24], ot[24];
    int nature, ability, friendship, iv[6], ev[6], tid, sid, ball, metLoc, metLv, gender;   /* gender: 0 male, 1 female, 2 none */
} Mon;


/* Gen 4 text -> plain ASCII (letters, digits and common punctuation; anything else becomes '?') */
static void g4text(const unsigned char *p, int nWords, char *out, int outN) {
    int n = 0;
    for (int i = 0; i != nWords && n < outN - 1; i++) {
        unsigned v = rd16(p + 2 * i);
        if (v == 0xFFFF || v == 0) break;
        char c = '?';
        if (v >= 0x121 && v <= 0x12A) c = (char)('0' + (v - 0x121));
        else if (v >= 0x12B && v <= 0x144) c = (char)('A' + (v - 0x12B));
        else if (v >= 0x145 && v <= 0x15E) c = (char)('a' + (v - 0x145));
        else if (v == 0x1DE) c = ' ';
        else if (v == 0x1AB) c = '!';
        else if (v == 0x1AC) c = '?';
        else if (v == 0x1AD) c = ',';
        else if (v == 0x1AE) c = '.';
        else if (v == 0x1B1) c = '/';
        else if (v == 0x1B3) c = '\'';
        else if (v == 0x1BE) c = '-';
        else if (v == 0x1BB || v == 0x246D) c = 'M';
        else if (v == 0x1BC || v == 0x246E) c = 'F';
        else if (v >= 0x160 && v <= 0x19F) c = 'e';
        out[n++] = c;
    }
    out[n] = 0;
}


static const char growthOf[] =
    "WWWWWWWWWMMMMMMWWWMMMMMMMMMMWWWWWWFFMMFFMMWWWMMMMMMMMMMMMSSW"
    "WWWWWWWWWWWSSWWWMMMMMMMMMMMMMSSWWWMMMMMMMSSMMMMMMMSSFMMMMMMS"
    "SMMMMMSSSSSMMMMMMMMMMSSSSSSSSSWWWWWWWWWWMMMMFFFFMSSMFFFFMMWW"
    "WWFFMWWWWFWWMMMMMWMFMMMMMMWMFFMMWSWMMMMSSFMMFSSSSMMMMSFMMMMM"
    "SFSSSSSSSSWWWWWWWWWWMMMMMMMMMWWWWWWWWMMSSSMMLLSSSEEEWWWLLFMF"
    "FWFSSSMMSSMMELWLLSSLLMMMFFFWWWWWEEELFFMMLLMMEEEEEEMWFFFFSFWM"
    "MMWWWEEESFSSSSSSSSSSSSSSSSWWWWWWWWWWWWMMWWWWWWWEEEEMMMWWMMMM"
    "MMMFLLMMFWFFFMMMMMMFWMSSSSWWSSSSMMSEESSSWMMSMMMFMMMWSMSMFMMS"
    "SSSSSSSSSSSWS";


/* experience needed for level n; g: S slow, M medium fast, F fast, W medium slow, E erratic, L fluctuating */
static long expForLevel(char g, long n) {
    long n3 = n * n * n;
    switch (g) {
    case 'F': return 4 * n3 / 5;
    case 'M': return n3;
    case 'W': return 6 * n3 / 5 - 15 * n * n + 100 * n - 140;
    case 'S': return 5 * n3 / 4;
    case 'E':
        if (n <= 50) return n3 * (100 - n) / 50;
        if (n <= 68) return n3 * (150 - n) / 100;
        if (n <= 98) return n3 * ((1911 - 10 * n) / 3) / 500;
        return n3 * (160 - n) / 100;
    default: /* L */
        if (n <= 15) return n3 * ((n + 1) / 3 + 24) / 50;
        if (n <= 35) return n3 * (n + 14) / 50;
        return n3 * (n / 2 + 32) / 50;
    }
}

static int levelFromExp(int species, unsigned long exp) {
    char g = (species >= 1 && species <= 493) ? growthOf[species - 1] : 'M';
    int lv = 1;
    for (int n = 2; n <= 100; n++) if ((long)exp >= expForLevel(g, n)) lv = n;
    return lv;
}


/* decodes a stored (136 byte) or party (236 byte) Pokemon. Returns 1 if it holds a valid Pokemon */
static int pk4Decode(const unsigned char *p, int party, Mon *m) {
    static const char *order[24] = { "ABCD","ABDC","ACBD","ACDB","ADBC","ADCB","BACD","BADC","BCAD","BCDA","BDAC","BDCA",
                                     "CABD","CADB","CBAD","CBDA","CDAB","CDBA","DABC","DACB","DBAC","DBCA","DCAB","DCBA" };
    memset(m, 0, sizeof(*m));
    unsigned long pid = rd32(p);
    unsigned cs = rd16(p + 6), sum = 0, w[64], pl[64];
    unsigned long s = cs;
    for (int i = 0; i != 64; i++) {
        s = (s * 0x41C64E6Dul + 0x6073ul) & 0xFFFFFFFFul;
        w[i] = rd16(p + 8 + 2 * i) ^ (unsigned)(s >> 16);
        sum = (sum + w[i]) & 0xFFFF;
    }
    if (sum != cs) return 0;
    int sv = (int)(((pid >> 13) & 31) % 24);
    for (int i = 0; i != 4; i++) {
        int b = order[sv][i] - 'A';
        for (int j = 0; j != 16; j++) pl[b * 16 + j] = w[i * 16 + j];
    }
    m->species = (int)pl[0];
    if (m->species < 1 || m->species > 493) return 0;
    m->item = (int)pl[1];
    m->shiny = (((pl[2] ^ pl[3]) ^ (pid >> 16) ^ (pid & 0xFFFF)) & 0xFFFF) < 8;
    m->exp = (unsigned long)pl[4] | ((unsigned long)pl[5] << 16);
    for (int i = 0; i != 4; i++) m->moves[i] = (int)pl[16 + i];
    m->egg = (int)((pl[25] >> 14) & 1);              /* bit 30 of the IV word */
    unsigned char nb[22];
    for (int i = 0; i != 11; i++) { nb[2 * i] = (unsigned char)(pl[32 + i] & 255); nb[2 * i + 1] = (unsigned char)(pl[32 + i] >> 8); }
    g4text(nb, 11, m->nick, sizeof(m->nick));
    m->level = levelFromExp(m->species, m->exp);
    {   /* details, by byte offset in the PK4 structure */
        unsigned char pb[128];
        for (int i = 0; i != 64; i++) { pb[2 * i] = (unsigned char)(pl[i] & 255); pb[2 * i + 1] = (unsigned char)(pl[i] >> 8); }
        #define PB(o) pb[(o) - 8]
        m->pid = pid; m->tid = (int)pl[2]; m->sid = (int)pl[3];
        m->friendship = PB(0x14); m->ability = PB(0x15);
        for (int i = 0; i != 6; i++) m->ev[i] = PB(0x18 + i);
        unsigned long ivw = (unsigned long)pl[24] | ((unsigned long)pl[25] << 16);
        for (int i = 0; i != 6; i++) m->iv[i] = (int)((ivw >> (5 * i)) & 31);
        m->nature = (int)(pid % 25);
        m->gender = (PB(0x40) & 4) ? 2 : ((PB(0x40) >> 1) & 1);
        m->ball = PB(0x86) ? PB(0x86) : PB(0x83);
        m->metLv = PB(0x84) & 0x7F;
        int game = PB(0x5F);
        m->metLoc = (game == 7 || game == 8 || game == 12) ? (PB(0x46) | (PB(0x47) << 8)) : (PB(0x80) | (PB(0x81) << 8));
        unsigned char ob[16];
        for (int i = 0; i != 8; i++) { ob[2 * i] = (unsigned char)(pl[48 + i] & 255); ob[2 * i + 1] = (unsigned char)(pl[48 + i] >> 8); }
        g4text(ob, 8, m->ot, sizeof(m->ot));
        #undef PB
    }
    if (party) {
        unsigned long q = pid;
        unsigned x[6];
        for (int i = 0; i != 6; i++) {
            q = (q * 0x41C64E6Dul + 0x6073ul) & 0xFFFFFFFFul;
            x[i] = rd16(p + 0x88 + 2 * i) ^ (unsigned)(q >> 16);
        }
        int lv = (int)(x[2] & 255);                 /* 0x8C */
        if (lv >= 1 && lv <= 100) m->level = lv;
        m->hp = (int)x[3]; m->maxhp = (int)x[4];    /* 0x8E, 0x90 */
    }
    m->ok = 1;
    return 1;
}
   /* extRet: Filters / Settings were opened from Game save tools; pwRet: the Pokewalker pages were opened from Game save tools */
static int infoMenu = 0, infoMenuRow = 0, dxFromSave = 0;


/* forms seen, from the Pokedex block (Unown list, 2-4 bit form fields) */
static int dexFormCount(const unsigned char *d, int ofs, int bits, int n, int is32) {
    unsigned long v = is32 ? rd32(d + ofs) : d[ofs];
    int mask = 0xFF >> (8 - bits), c = 0;
    for (int i = 0; i != n; i++) if ((int)((v >> (i * bits)) & mask) != mask) c++;
    return c;
}





typedef struct { const char *name; short x, y; unsigned char kind, region; unsigned short first, n; } MapLoc;

typedef struct { unsigned short sp; unsigned char lo, hi, rate, method, vt, cond, area; } MapEnc;
#include "dppt_data.h"


/* time of day for the pictures: 0 Auto (3DS clock), 1 Morning, 2 Day, 3 Evening, 4 Night */
#define TOD_FILE SAVE_DIR "/tod.cfg"
static int todSet = -1;

static void todLoad(void) {
    if (todSet >= 0) return;
    todSet = 0;
    FILE *f = fopen(TOD_FILE, "rb");
    if (f) { int c = fgetc(f); if (c >= 0 && c <= 4) todSet = c; fclose(f); }
}

/* the band in use now: 1 morning, 2 day, 3 evening, 4 night (game bands) */
static int todNow(void) {
    todLoad();
    if (todSet) return todSet;
    time_t t = time(NULL);
    struct tm *lt = localtime(&t);
    int h = lt ? lt->tm_hour : 12;
    return h >= 4 && h < 10 ? 1 : (h >= 10 && h < 18 ? 2 : (h >= 18 && h < 20 ? 3 : 4));
}
#define DEX_FILE "romfs:/pokedex.bin"
#define DEXSPR_FILE "romfs:/dexspr.bin"
static int dxSel = 1, dxScr = 0, dxDetail = 0, dxPage = 0, dxPgScr = 0, dxSlot = 0, dxTexSlot = -1, dxTexOk = 0;

static u8 *dxBin = NULL;

static size_t dxLen = 0;

static const char *dxErr = "";

static u8 *dxSprTab = NULL;
          /* slot table of dexspr.bin: 20 bytes per slot */
static int dxNSlots = 0;

static short dxSlotFirst[495], dxSlotN[495], dxPre[495];

static C3D_Tex dxTex[2];

static const char *const dxTypeName[18] = { "Normal", "Fighting", "Flying", "Poison", "Ground", "Rock", "Bug", "Ghost", "Steel", "???", "Fire", "Water", "Grass", "Electric", "Psychic", "Ice", "Dragon", "Dark" };

static const char *const dxEggName[16] = { "-", "Monster", "Water 1", "Bug", "Flying", "Field", "Fairy", "Grass", "Human-Like", "Water 3", "Mineral", "Amorphous", "Water 2", "Ditto", "Dragon", "No Eggs" };

static const char *const dxGrowName[6] = { "Medium Fast", "Erratic", "Fluctuating", "Medium Slow", "Fast", "Slow" };

static const char *const dxStatName[6] = { "HP", "Attack", "Defense", "Speed", "Sp. Atk", "Sp. Def" };

static const char *const dxCatName[3] = { "Phys", "Spec", "Status" };

static u32 dxTypeCol(int t) {
    static const unsigned char c[18][3] = { {168,168,120}, {192,48,40}, {168,144,240}, {160,64,160}, {224,192,104}, {184,160,56}, {168,184,32}, {112,88,152}, {184,184,208}, {104,160,144},
                                            {240,128,48}, {104,144,240}, {120,200,80}, {248,208,48}, {248,88,136}, {152,216,216}, {112,56,248}, {112,88,72} };
    if (t < 0 || t > 17) t = 9;
    return C2D_Color32(c[t][0], c[t][1], c[t][2], 255);
}

static u16 dxRd16(const u8 *p) { return (u16)(p[0] | (p[1] << 8)); }

static const u8 *dxRec(int sp) {
    if (!dxBin || sp < 1 || sp > 493) return NULL;
    return dxBin + 10 + 4 * 493 + (size_t)(dxBin[10 + 4 * (sp - 1)] | (dxBin[11 + 4 * (sp - 1)] << 8) | (dxBin[12 + 4 * (sp - 1)] << 16) | ((size_t)dxBin[13 + 4 * (sp - 1)] << 24));
}

static const u8 *dxTmList(void) { return dxBin + (dxBin[6] | (dxBin[7] << 8) | (dxBin[8] << 16) | ((size_t)dxBin[9] << 24)); }

static const u8 *dxMoveTab(void) { return dxTmList() + 200; }

/* offsets inside a record */
#define DX_LVL 37
static const u8 *dxLvlMoves(const u8 *r, int *n) { *n = r[DX_LVL]; return r + DX_LVL + 1; }

static const u8 *dxEggMoves(const u8 *r, int *n) { int a; const u8 *p = dxLvlMoves(r, &a); p += 3 * a; *n = p[0]; return p + 1; }

static const u8 *dxEvos(const u8 *r, int *n) { int a, b; const u8 *p = dxEggMoves(r, &a); p += 2 * a; (void)b; *n = p[0]; return p + 1; }

static int dxLoad(void) {
    if (dxBin) return 1;
    FILE *f = fopen(DEX_FILE, "rb");
    if (!f) { dxErr = "pokedex.bin is missing from the app"; return 0; }
    fseek(f, 0, SEEK_END); long n = ftell(f); fseek(f, 0, SEEK_SET);
    u8 *b = (u8 *)malloc((size_t)n);
    if (!b || fread(b, 1, (size_t)n, f) != (size_t)n || memcmp(b, "DPX1", 4) != 0) { fclose(f); free(b); dxErr = "pokedex.bin is damaged"; return 0; }
    fclose(f);
    dxBin = b; dxLen = (size_t)n;
    memset(dxPre, 0, sizeof dxPre);
    for (int sp = 1; sp <= 493; sp++) {
        int ne; const u8 *e = dxEvos(dxRec(sp), &ne);
        for (int i = 0; i != ne; i++) { int t = dxRd16(e); if (t >= 1 && t <= 493 && !dxPre[t]) dxPre[t] = (short)sp; e += 3 + e[2]; }
    }
    f = fopen(DEXSPR_FILE, "rb");
    memset(dxSlotFirst, 0, sizeof dxSlotFirst); memset(dxSlotN, 0, sizeof dxSlotN);
    if (f) {
        u8 hd[8];
        if (fread(hd, 1, 8, f) == 8 && !memcmp(hd, "DSP2", 4)) {
            int ns = hd[4] | (hd[5] << 8);
            u8 *t = (u8 *)malloc((size_t)ns * 20);
            if (t && fread(t, 1, (size_t)ns * 20, f) == (size_t)ns * 20) {
                dxSprTab = t; dxNSlots = ns;
                for (int i = 0; i != ns; i++) { int sp = t[i * 20] | (t[i * 20 + 1] << 8); if (sp < 1 || sp > 493) continue; if (!dxSlotN[sp]) dxSlotFirst[sp] = (short)i; dxSlotN[sp]++; }
            } else free(t);
        }
        fclose(f);
    }
    return 1;
}

static void dxFreeTex(void) {
    if (dxTexOk) { C3D_TexDelete(&dxTex[0]); C3D_TexDelete(&dxTex[1]); }
    dxTexOk = 0; dxTexSlot = -1;
}

/* build the two textures (normal, shiny) of one sprite slot */
static int dxBackView = 0;
           /* 0 front, 1 back */
static void dxLoadSprite(int slot) {
    if (slot * 2 + dxBackView == dxTexSlot) return;
    dxFreeTex();
    if (!dxSprTab || slot < 0 || slot >= dxNSlots) return;
    FILE *f = fopen(DEXSPR_FILE, "rb");
    if (!f) return;
    u32 off = (u32)(dxSprTab[slot * 20 + 14] | (dxSprTab[slot * 20 + 15] << 8) | (dxSprTab[slot * 20 + 16] << 16) | ((u32)dxSprTab[slot * 20 + 17] << 24));
    static u8 buf[6464];
    int ok = fseek(f, (long)off, SEEK_SET) == 0 && fread(buf, 1, sizeof buf, f) == sizeof buf;
    fclose(f);
    if (!ok) return;
    if (!C3D_TexInit(&dxTex[0], 128, 128, GPU_RGBA5551)) return;
    if (!C3D_TexInit(&dxTex[1], 128, 128, GPU_RGBA5551)) { C3D_TexDelete(&dxTex[0]); return; }
    for (int k = 0; k != 2; k++) {
        u16 pal[16];
        const u8 *pix4 = buf + (dxBackView ? 3200 : 0);
        for (int i = 0; i != 16; i++) {
            u16 v = dxRd16(buf + 6400 + 32 * k + 2 * i);
            pal[i] = (u16)(((v & 31) << 11) | (((v >> 5) & 31) << 6) | (((v >> 10) & 31) << 1) | 1);
        }
        u16 *dst = (u16 *)dxTex[k].data;
        memset(dst, 0, 128 * 128 * 2);
        for (int y = 0; y != 80; y++) for (int x = 0; x != 80; x++) {
            int j = y * 80 + x, v = (pix4[j >> 1] >> ((j & 1) * 4)) & 15;
            if (!v) continue;
            int m = (x & 1) | ((y & 1) << 1) | ((x & 2) << 1) | ((y & 2) << 2) | ((x & 4) << 2) | ((y & 4) << 3);
            dst[((y >> 3) * 16 + (x >> 3)) * 64 + m] = pal[v];
        }
        GSPGPU_FlushDataCache(dst, 128 * 128 * 2);
        C3D_TexSetFilter(&dxTex[k], GPU_NEAREST, GPU_NEAREST);
        C3D_TexSetWrap(&dxTex[k], GPU_CLAMP_TO_EDGE, GPU_CLAMP_TO_EDGE);
    }
    dxTexOk = 1; dxTexSlot = slot * 2 + dxBackView;
}

static void dxDrawSprite(int k, float x, float y, float z) {
    if (!dxTexOk) return;
    Tex3DS_SubTexture sub;
    sub.width = 80; sub.height = 80;
    sub.left = 0.0f; sub.right = 80.0f / 128; sub.top = 1.0f; sub.bottom = 1.0f - 80.0f / 128;
    C2D_Image img = { &dxTex[k], &sub };
    C2D_DrawImageAt(img, x, y, Z_ROW, NULL, z, z);
}

static int dxPicIdx(void) { int n = dxSlotN[dxSel] * 2; return n ? (dxSlot % n + n) % n : 0; }

static int dxSlotCur(void) { if (!dxSlotN[dxSel]) return -1; dxBackView = dxPicIdx() & 1; return dxSlotFirst[dxSel] + dxPicIdx() / 2; }

static const char *dxSlotLabel(int slot) {
    static char b[16];
    memcpy(b, dxSprTab + slot * 20 + 3, 11); b[11] = 0;
    return b[0] == 'F' && b[1] == ':' ? b + 2 : b;
}

/* version of the wild encounters: 1 HG only, 2 SS only, 3 both, 0 not wild */
static unsigned char dxVerC[495], dxVerOk;

static int dxVersion(int sp) {
    if (sp < 0 || sp > 493) return 0;
    if (!dxVerOk) {                                   /* one pass over mapEnc, then a table lookup */
        for (int i = 0; i != NUM_MAPENC; i++) if (mapEnc[i].sp <= 493) dxVerC[mapEnc[i].sp] |= mapEnc[i].vt & 3 ? (mapEnc[i].vt & 3) : 3;
        dxVerOk = 1;
    }
    return dxVerC[sp];
}

static int dxAct = 0, dxActId = 0, dxAux = 0, dxAuxId = 0, dxCur = 0, dxFilt = 0, dxMvType = -1, dxSave = 0;

static void dxCurFix(void);

static int dxCaught(int sp), dxSeen(int sp);

typedef struct { char l[56]; char r[40]; u32 col; short hdr, act; int id; } DxRow;

#define DX_MAXROWS 1400
static DxRow dxr[DX_MAXROWS];

static int dxN = 0;

static void dxAdd(u32 col, int hdr, const char *l, const char *fmt, ...) {
    if (dxN >= DX_MAXROWS) return;
    DxRow *r = &dxr[dxN++];
    snprintf(r->l, sizeof r->l, "%s", l);
    r->r[0] = 0;
    if (fmt) { va_list ap; va_start(ap, fmt); vsnprintf(r->r, sizeof r->r, fmt, ap); va_end(ap); }
    r->col = col; r->hdr = (short)hdr; r->act = (short)dxAct; r->id = dxActId;
    dxAct = 0; dxActId = 0;
}

static void dxMoveRow(u32 col, const char *pre, int mv) {
    char l[56];
    snprintf(l, sizeof l, "%s%s", pre, mv > 0 && mv < 468 ? moveNames[mv] : "?");
    const u8 *m = dxMoveTab() + 5 * mv;
    if (mv > 0 && mv < 468) {
        char pw[8], ac[8];
        if (m[2]) snprintf(pw, sizeof pw, "%d", m[2]); else snprintf(pw, sizeof pw, "-");
        if (m[3]) snprintf(ac, sizeof ac, "%d", m[3]); else snprintf(ac, sizeof ac, "-");
        dxAct = 1; dxActId = mv;
        dxAdd(col, 0, l, "%s %s %s %s %dpp", dxTypeName[m[0] > 17 ? 9 : m[0]], dxCatName[m[1] > 2 ? 2 : m[1]], pw, ac, m[4]);
    } else dxAdd(col, 0, l, NULL);
}

static void dxFamily(int sp, int depth, int from) {
    char l[56];
    int ne; const u8 *e = dxEvos(dxRec(sp), &ne);
    snprintf(l, sizeof l, "%*s%s%s", depth * 2, "", sp == dxSel ? "> " : "", dexNameOf(sp));
    if (sp != dxSel) { dxAct = 3; dxActId = sp; }
    if (dxSave) dxAdd(sp == dxSel ? cGold : (dxCaught(sp) ? cGC : cText), 0, l, "#%03d  %s", sp, dxCaught(sp) ? "caught" : dxSeen(sp) ? "seen" : "");
    else dxAdd(sp == dxSel ? cGold : cText, 0, l, from ? "#%03d" : "#%03d", sp);
    for (int i = 0; i != ne; i++) {
        int t = dxRd16(e), n = e[2];
        char tx[48]; memcpy(tx, e + 3, n < 47 ? n : 47); tx[n < 47 ? n : 47] = 0;
        snprintf(l, sizeof l, "%*s-> %s", depth * 2 + 1, "", tx);
        dxAdd(cDim, 0, l, NULL);
        if (t >= 1 && t <= 493) dxFamily(t, depth + 1, 1);
        e += 3 + n;
    }
}
#define DEXFLV_FILE "romfs:/dexflv.bin"
static u8 *dxFlv = NULL;

static int dxFlvTried = 0;

/* kind: 0 HeartGold entry, 1 SoulSilver entry, 2 move, 3 ability */
static const char *dxFlvTxt(int kind, int i) {
    static const int base[4] = { 0, 494, 988, 1456 }, cnt[4] = { 494, 494, 468, 124 };
    if (!dxFlvTried) {
        dxFlvTried = 1;
        FILE *f = fopen(DEXFLV_FILE, "rb");
        if (f) {
            fseek(f, 0, SEEK_END); long n = ftell(f); fseek(f, 0, SEEK_SET);
            u8 *b = (u8 *)malloc((size_t)n);
            if (b && fread(b, 1, (size_t)n, f) == (size_t)n && n > 10 + 4 * 1580 && !memcmp(b, "DFL1", 4)) dxFlv = b; else free(b);
            fclose(f);
        }
    }
    if (!dxFlv || kind < 0 || kind > 3 || i < 0 || i >= cnt[kind]) return "";
    const u8 *t = dxFlv + 10 + 4 * (base[kind] + i);
    u32 o = (u32)(t[0] | (t[1] << 8) | (t[2] << 16) | ((u32)t[3] << 24));
    return (const char *)(dxFlv + 10 + 4 * 1580 + o);
}

/* adds text broken into rows of at most w characters */
static void dxWrap(u32 col, const char *txt, int w) {
    int n = (int)strlen(txt), p = 0;
    while (p < n) {
        int e = p + w;
        if (e >= n) e = n; else { while (e > p && txt[e] != ' ') e--; if (e == p) e = p + w; }
        char l[56]; int len = e - p; if (len > 55) len = 55;
        memcpy(l, txt + p, (size_t)len); l[len] = 0;
        dxAdd(col, 0, l, NULL);
        p = e; while (txt[p] == ' ') p++;
    }
}

/* who hands over a gift Pokemon and where, shown under the gift rows of the WHERE page */
static const char *dxGiftNote(int sp, const char *loc, int area) {
    const char *a = area ? mapAreaName[area] : "";
    if (!strcmp(loc, "New Bark Town")) return "Professor Elm's lab: choose one of the three Poke Balls on the table.";
    if (!strcmp(loc, "Pallet Town")) return "Professor Oak's lab: choose one of the three Poke Balls, after you beat Red.";
    if (!strcmp(loc, "Saffron City")) return "Silph Co.: the president gives you one Hoenn starter, after you beat Red and have a Kanto starter.";
    if (!strcmp(loc, "Pewter City")) return "Pewter Museum of Science: hand the matching fossil to the scientist to have it revived.";
    if (!strcmp(loc, "Celadon City")) return "Celadon Game Corner Prize Corner: trade in coins for it.";
    if (!strcmp(loc, "Violet City")) {
        if (sp == 175) return "Poke Mart: Elm's assistant gives you the Egg after you win the Zephyr Badge.";
        return "Pokemon Center: give the Ruins of Alph password to get an Egg (Mareep, Wooper or Slugma).";
    }
    if (!strcmp(loc, "Goldenrod City")) {
        if (!strcmp(a, "Bill's House")) return "Bill's house: Bill gives you Eevee.";
        if (!strcmp(a, "North Gate")) return "North Gate: an officer gives you a Spearow carrying a letter to deliver on Route 31.";
        return "Goldenrod Game Corner prize counter: trade in coins for it.";
    }
    if (!strcmp(loc, "Cianwood City")) return sp == 213 ? "Kirk's house: the Mania gives you Shuckle." : "Cianwood Pokemon Center: a visitor gives you Tentacool.";
    if (!strcmp(loc, "Mt. Mortar")) return "Lower cave: beat the Karate King and he gives you Tyrogue.";
    if (!strcmp(loc, "Dragon's Den")) return "Shrine in the den: the elder gives you a Dratini after you answer his questions.";
    return NULL;
}

/* type chart, generation IV: attacker, defender, 0 no effect / 1 not very effective / 2 super effective */
static const signed char dxChart[][3] = {
    {0,5,1},{0,8,1},{0,7,0},
    {10,10,1},{10,11,1},{10,12,2},{10,15,2},{10,6,2},{10,5,1},{10,16,1},{10,8,2},
    {11,10,2},{11,11,1},{11,12,1},{11,4,2},{11,5,2},{11,16,1},
    {13,11,2},{13,13,1},{13,12,1},{13,4,0},{13,2,2},{13,16,1},
    {12,10,1},{12,11,2},{12,12,1},{12,3,1},{12,4,2},{12,2,1},{12,6,1},{12,5,2},{12,16,1},{12,8,1},
    {15,10,1},{15,11,1},{15,12,2},{15,15,1},{15,4,2},{15,2,2},{15,16,2},{15,8,1},
    {1,0,2},{1,15,2},{1,3,1},{1,2,1},{1,14,1},{1,6,1},{1,5,2},{1,7,0},{1,17,2},{1,8,2},
    {3,12,2},{3,3,1},{3,4,1},{3,5,1},{3,7,1},{3,8,0},
    {4,10,2},{4,13,2},{4,12,1},{4,3,2},{4,2,0},{4,6,1},{4,5,2},{4,8,2},
    {2,13,1},{2,12,2},{2,1,2},{2,6,2},{2,5,1},{2,8,1},
    {14,1,2},{14,3,2},{14,14,1},{14,17,0},{14,8,1},
    {6,10,1},{6,12,2},{6,1,1},{6,3,1},{6,2,1},{6,14,2},{6,7,1},{6,17,2},{6,8,1},
    {5,10,2},{5,15,2},{5,1,1},{5,4,1},{5,2,2},{5,6,2},{5,8,1},
    {7,0,0},{7,14,2},{7,7,2},{7,17,1},{7,8,1},
    {16,16,2},{16,8,1},
    {17,1,1},{17,14,2},{17,7,2},{17,17,1},{17,8,1},
    {8,10,1},{8,11,1},{8,13,1},{8,15,2},{8,5,2},{8,8,1}
};

static int dxMul(int atk, int def) {   /* x4 scale: 0, 2 (half), 4, 8 */
    for (unsigned i = 0; i != sizeof dxChart / sizeof dxChart[0]; i++)
        if (dxChart[i][0] == atk && dxChart[i][1] == def) return dxChart[i][2] == 0 ? 0 : dxChart[i][2] == 1 ? 2 : 8;
    return 4;
}

static const unsigned char dxAtkTypes[17] = { 0, 1, 2, 3, 4, 5, 6, 7, 8, 10, 11, 12, 13, 14, 15, 16, 17 };

static int dxAbilIs(int id, const char *nm) { return id > 0 && id < 319 && !strcasecmp(abilityNames[id], nm); }

static void dxTypeRow(u32 col, const char *head, int mask) {
    char l[200]; int n = snprintf(l, sizeof l, "%s", head);
    int first = 1;
    for (int i = 0; i != 17; i++) if (mask & (1 << i)) { n += snprintf(l + n, sizeof l - (size_t)n, "%s%s", first ? "" : ", ", dxTypeName[dxAtkTypes[i]]); first = 0; }
    dxWrap(col, l, 50);
}

static void dxBuildMatch(const u8 *r) {
    int t1 = r[6] > 17 ? 9 : r[6], t2 = r[7] > 17 ? 9 : r[7];
    int g[5] = { 0, 0, 0, 0, 0 };   /* x4, x2, x1/2, x1/4, x0 */
    for (int i = 0; i != 17; i++) {
        int m = dxMul(dxAtkTypes[i], t1);
        if (t2 != t1) m = m * dxMul(dxAtkTypes[i], t2) / 4;
        if (m == 0) g[4] |= 1 << i; else if (m >= 16) g[0] |= 1 << i; else if (m == 8) g[1] |= 1 << i; else if (m == 2) g[2] |= 1 << i; else if (m == 1) g[3] |= 1 << i;
    }
    dxAdd(cGold, 1, "DAMAGE TAKEN", "%s%s%s", dxTypeName[t1], t2 != t1 ? " / " : "", t2 != t1 ? dxTypeName[t2] : "");
    static const char *const hd[5] = { "Takes x4 from", "Takes x2 from", "Takes x1/2 from", "Takes x1/4 from", "Immune to" };
    static const int ordr[5] = { 0, 1, 2, 3, 4 };
    int any = 0;
    for (int k = 0; k != 5; k++) if (g[ordr[k]]) { dxAdd(k < 2 ? cRed : k == 4 ? cCyan : cGC, 0, hd[k], NULL); dxTypeRow(cText, "  ", g[ordr[k]]); any = 1; }
    if (!any) dxAdd(cDim, 0, "Takes normal damage from everything.", NULL);
    int shown = 0;
    for (int a = 0; a != 2; a++) {
        int id = r[8 + a];
        if (!id || (a && id == r[8])) continue;
        const char *tx = NULL;
        if (dxAbilIs(id, "Levitate")) tx = "Immune to Ground moves.";
        else if (dxAbilIs(id, "Flash Fire")) tx = "Immune to Fire moves (and powers up its own).";
        else if (dxAbilIs(id, "Volt Absorb")) tx = "Immune to Electric moves (heals instead).";
        else if (dxAbilIs(id, "Motor Drive")) tx = "Immune to Electric moves (Speed up instead).";
        else if (dxAbilIs(id, "Water Absorb")) tx = "Immune to Water moves (heals instead).";
        else if (dxAbilIs(id, "Dry Skin")) tx = "Immune to Water (heals); Fire does x1.25.";
        else if (dxAbilIs(id, "Wonder Guard")) tx = "Only super effective moves can hit it.";
        else if (dxAbilIs(id, "Thick Fat")) tx = "Fire and Ice damage is halved.";
        else if (dxAbilIs(id, "Heatproof")) tx = "Fire damage is halved.";
        else if (dxAbilIs(id, "Filter") || dxAbilIs(id, "Solid Rock")) tx = "Super effective damage is x0.75.";
        if (!tx) continue;
        if (!shown) { dxAdd(cGold, 1, "ABILITY EFFECTS", NULL); shown = 1; }
        dxAct = 2; dxActId = id;
        dxAdd(cText, 0, abilityNames[id], NULL);
        dxWrap(cDim, tx, 50);
    }
}

static void dxBuildBreed(const u8 *r) {
    int g1 = r[18] & 15, g2 = r[19] & 15, root = dxSel;
    for (int g = 0; g != 8 && dxPre[root]; g++) root = dxPre[root];
    dxAdd(cGold, 1, "BREEDING", NULL);
    if (r[14] == 255) dxAdd(cText, 0, "Gender", "none"); else dxAdd(cText, 0, "Gender", "%d%% male  %d%% female", (254 - r[14]) * 1000 / 2540, r[14] * 1000 / 2540);
    dxAdd(cText, 0, "Egg groups", "%s%s%s", dxEggName[g1], g2 != g1 ? " / " : "", g2 != g1 ? dxEggName[g2] : "");
    dxAdd(cText, 0, "Egg steps to hatch", "%d", (r[15] + 1) * 255);
    if (g1 != 15) {
        dxAct = 3; dxActId = root;
        dxAdd(cText, 0, "Egg hatches as", "%s", dexNameOf(root));
    }
    { int n; dxEggMoves(r, &n); dxAdd(cText, 0, "Egg moves", "%d (see EGG, TM, HM)", n); }
    if (g1 == 15) { dxAdd(cRed, 0, "Cannot breed.", NULL); return; }
    if (g1 == 13) { dxWrap(cDim, "Ditto breeds with any Pokemon that can have eggs (except another Ditto). The baby is the other parent's species.", 50); return; }
    if (r[14] == 255) { dxAdd(cDim, 0, "Genderless: can only breed with a Ditto.", NULL); return; }
    if (r[14] == 0) dxAdd(cDim, 0, "Male only: needs a female partner or a Ditto.", NULL);
    if (r[14] == 254) dxAdd(cDim, 0, "Female only: needs a male partner or a Ditto.", NULL);
    for (int gi = 0; gi != 2; gi++) {
        int grp = gi ? g2 : g1;
        if (gi && g2 == g1) break;
        int n = 0, hdr = dxN;
        dxAdd(cCyan, 1, dxEggName[grp], NULL);
        for (int sp = 1; sp <= 493; sp++) {
            const u8 *o = dxRec(sp);
            if (sp == dxSel || o[14] == 255) continue;
            if ((o[18] & 15) != grp && (o[19] & 15) != grp) continue;
            if ((o[18] & 15) == 15 || (o[18] & 15) == 13) continue;
            if (r[14] == 0 && o[14] == 0) continue;
            if (r[14] == 254 && o[14] == 254) continue;
            dxAct = 3; dxActId = sp;
            dxAdd(cText, 0, dexNameOf(sp), "#%03d", sp);
            n++;
        }
        if (hdr < dxN) snprintf(dxr[hdr].r, sizeof dxr[hdr].r, "%d Pokemon", n);
    }
}

static unsigned char dxEff[495];

/* how a Pokemon is obtained in DPPt: 1 wild, 2 static encounter, 4 gift, 8 in-game trade, 16 roaming, 32 event (Ranger) */
static int dxWalkerHas(int sp) { (void)sp; return 0; }

static unsigned char dxHowC[495], dxHowOk;

static int dxHowBits(int sp) {
    if (sp < 0 || sp > 493) return 0;
    if (!dxHowOk) {                                   /* one pass over mapEnc and the courses, then a table lookup */
        for (int i = 0; i != NUM_MAPENC; i++) {
            int q = mapEnc[i].sp, m = mapEnc[i].method;
            if (q > 493) continue;
            dxHowC[q] |= m <= 8 ? 1 : m == 9 ? 16 : (m == 10 || m == 11 || m == 12) ? 2 : (m == 13 || m == 14) ? 4 : m == 15 ? 8 : 32;
        }
        for (int q = 1; q <= 493; q++) if (dxWalkerHas(q)) dxHowC[q] |= 64;
        dxHowOk = 1;
    }
    return dxHowC[sp];
}

static int dxOneTime(int sp) { return sp == 144 || sp == 145 || sp == 146 || sp == 150 || sp == 249 || sp == 250 || (sp >= 377 && sp <= 384); }

static void dxBuildOther(void);

static void dxBuildPg(void) {
    const u8 *r = dxRec(dxSel);
    if (!r) return;
    if (dxPage == 0) {
        dxAdd(cGold, 1, "POKEDEX ENTRY", NULL);
        { const char *hg = dxFlvTxt(0, dxSel), *ss = dxFlvTxt(1, dxSel);
          if (!hg[0]) dxAdd(cDim, 0, "(dexflv.bin is missing from the app)", NULL);
          else if (!strcmp(hg, ss)) dxWrap(cText, hg, 52);
          else { dxAdd(cRed, 0, "Diamond", NULL); dxWrap(cText, hg, 52); dxAdd(cGC, 0, "Pearl", NULL); dxWrap(cText, ss, 52); } }
        dxAdd(cGold, 1, "ABILITIES", NULL);
        for (int a = 0; a != 2; a++) {
            if (a && r[8 + a] == r[8]) continue;
            if (r[8 + a]) { dxAct = 2; dxActId = r[8 + a]; dxAdd(cText, 0, abilityNames[r[8 + a]], a ? "ability 2" : "ability 1"); }
        }
        if (!r[8] && !r[9]) dxAdd(cDim, 0, "None", NULL);
        dxAdd(cGold, 1, "BREEDING", NULL);
        if (r[14] == 255) dxAdd(cText, 0, "Gender", "none"); else dxAdd(cText, 0, "Gender", "%d%% male  %d%% female", (254 - r[14]) * 1000 / 2540, r[14] * 1000 / 2540);
        dxAdd(cText, 0, "Egg groups", "%s%s%s", dxEggName[r[18] & 15], r[19] != r[18] ? " / " : "", r[19] != r[18] ? dxEggName[r[19] & 15] : "");
        dxAdd(cText, 0, "Egg steps to hatch", "%d", (r[15] + 1) * 255);
        dxAdd(cGold, 1, "TRAINING", NULL);
        dxAdd(cText, 0, "Catch rate", "%d", r[10]);
        dxAdd(cText, 0, "Base friendship", "%d", r[16]);
        dxAdd(cText, 0, "Growth rate", "%s", dxGrowName[r[17] > 5 ? 0 : r[17]]);
        dxAdd(cText, 0, "Base experience", "%d", r[11]);
        { int ev = dxRd16(r + 12); char s[40] = ""; for (int i = 0; i != 6; i++) if ((ev >> (2 * i)) & 3) { size_t n = strlen(s); snprintf(s + n, sizeof s - n, "%s%d %s", n ? ", " : "", (ev >> (2 * i)) & 3, dxStatName[i]); }
          dxAdd(cText, 0, "EVs when beaten", "%s", s[0] ? s : "none"); }
    } else if (dxPage == 1) {
        dxBuildMatch(r);
    } else if (dxPage == 2) {
        int n; const u8 *p = dxLvlMoves(r, &n);
        dxAdd(cGold, 1, "LEVEL-UP MOVES", "%d", n);
        for (int i = 0; i != n; i++) { char pre[16]; snprintf(pre, sizeof pre, "Lv %2d  ", p[3 * i + 2]); dxMoveRow(cText, pre, dxRd16(p + 3 * i)); }
    } else if (dxPage == 3) {
        int n; const u8 *p = dxEggMoves(r, &n);
        dxAdd(cGold, 1, "EGG MOVES", "%d", n);
        for (int i = 0; i != n; i++) dxMoveRow(cText, "", dxRd16(p + 2 * i));
        if (!n) dxAdd(cDim, 0, "None", NULL);
        const u8 *tm = dxTmList();
        int c = 0;
        for (int i = 0; i != 100; i++) if ((r[24 + i / 8] >> (i % 8)) & 1) c++;
        dxAdd(cGold, 1, "TM / HM MOVES", "%d", c);
        for (int i = 0; i != 100; i++) if ((r[24 + i / 8] >> (i % 8)) & 1) {
            char pre[16];
            if (i < 92) snprintf(pre, sizeof pre, "TM%02d  ", i + 1); else snprintf(pre, sizeof pre, "HM%02d  ", i - 91);
            dxMoveRow(cText, pre, dxRd16(tm + 2 * i));
        }
        if (!c) dxAdd(cDim, 0, "None", NULL);
    } else if (dxPage == 4) {
        dxBuildBreed(r);
    } else if (dxPage == 5) {
        int root = dxSel;
        for (int g = 0; g != 8 && dxPre[root]; g++) root = dxPre[root];
        dxAdd(cGold, 1, "EVOLUTION FAMILY", NULL);
        dxFamily(root, 0, 0);
        int ne; dxEvos(r, &ne);
        if (!ne && !dxPre[dxSel]) dxAdd(cDim, 0, "Does not evolve.", NULL);
    } else if (dxPage == 7) {
        dxBuildOther();
    } else {
        int v = dxVersion(dxSel), hb = dxHowBits(dxSel), pre = dxPre[dxSel];
        dxAdd(cGold, 1, "HOW TO GET IT IN DPPt", v == 0 ? "" : v == 3 ? "both versions" : v == 1 ? "Diamond only" : "Pearl only");
        if (hb & 1) dxAdd(cGC, 0, "Wild: it can be caught again and again.", NULL);
        if (hb & 2) {
            dxAdd(cGold, 0, "Static encounter: one set Pokemon, not random.", NULL);
            dxAdd(cDim, 0, dxOneTime(dxSel) ? "  Usually a one-time catch: save before the battle." : "  Save first; a faint or a run may cost you the chance.", NULL);
        }
        if (hb & 4) dxAdd(cGold, 0, "Gift: handed to you, usually only once.", NULL);
        if (hb & 8) dxAdd(cGold, 0, "In-game trade: you hand over a specific Pokemon.", NULL);
        if (hb & 16) dxAdd(cGold, 0, "Roaming: it moves between routes (a chase).", NULL);
        if (hb & 32) dxAdd(cGold, 0, "Event: Pokemon Ranger or a special distribution.", NULL);
        if (hb & 64) dxAdd(cGold, 0, "Pokewalker: walk a course with it (see below).", NULL);
        if (pre) {
            int ne; const u8 *ev = dxEvos(dxRec(pre), &ne);
            char tx[48] = "";
            for (int i = 0; i != ne; i++) { if (dxRd16(ev) == dxSel) { int n = ev[2]; memcpy(tx, ev + 3, n < 47 ? (size_t)n : 47); tx[n < 47 ? n : 47] = 0; break; } ev += 3 + ev[2]; }
            char l[56]; snprintf(l, sizeof l, "%s %s", hb ? "Also evolves from" : "Must evolve from", dexNameOf(pre));
            dxAct = 3; dxActId = pre;
            dxAdd(cCyan, 0, l, "%s", tx);
        } else if (!hb) {
            int ne; const u8 *ev = dxEvos(r, &ne);
            if (ne && dxEff[dxSel] >= 12 && dxEff[dxSel] <= 19) { char l[56]; snprintf(l, sizeof l, "Breed: hatch from an Egg of %s", dexNameOf(dxRd16(ev))); dxAct = 3; dxActId = dxRd16(ev); dxAdd(cCyan, 0, l, NULL); }
        }
        int found = 0;
        for (int li = 0; li != NUM_MAPLOC; li++) {
            const MapLoc *L = &mapLoc[li];
            int any = 0;
            const char *lastGn = NULL;
            for (int i = L->first; i != L->first + L->n; i++) {
                const MapEnc *e = &mapEnc[i];
                if (e->sp != dxSel) continue;
                if (!any) { dxAdd(cCyan, 1, L->name, NULL); any = 1; }
                int ver = e->vt & 3, tm = e->vt >> 2;
                char x[80] = "";
                if (tm != 7 && tm) snprintf(x, sizeof x, "%s%s%s", (tm & 1) ? "Morn " : "", (tm & 2) ? "Day " : "", (tm & 4) ? "Night " : "");
                if (e->cond) { size_t n = strlen(x); snprintf(x + n, sizeof x - n, "%s", mapCondName[e->cond]); }
                if (ver && ver != 3) { size_t n = strlen(x); snprintf(x + n, sizeof x - n, "%s%s only", n ? " " : "", ver == 1 ? "HG" : "SS"); }
                char l[56], rt[40];
                snprintf(l, sizeof l, "%s%s%s", e->area ? mapAreaName[e->area] : "", e->area ? ": " : "", mapMethodName[e->method]);
                if (e->method >= 10) snprintf(rt, sizeof rt, e->lo == e->hi ? "Lv %d" : "Lv %d-%d", e->lo, e->hi);
                else if (e->lo == e->hi) snprintf(rt, sizeof rt, "Lv %d %d%%", e->lo, e->rate);
                else snprintf(rt, sizeof rt, "Lv %d-%d %d%%", e->lo, e->hi, e->rate);
                dxAdd(cText, 0, l, "%s", rt);
                if (x[0]) { char y[60]; snprintf(y, sizeof y, "    %s", x); dxAdd(cDim, 0, y, NULL); }
                if (e->method == 13 || e->method == 14) {
                    const char *gn = dxGiftNote(dxSel, L->name, e->area);
                    if (gn && gn != lastGn) dxWrap(cGC, gn, 50);
                    lastGn = gn;
                }
                found++;
            }
        }
        if (!found && !pre && !(dxEff[dxSel] >= 12 && dxEff[dxSel] <= 19)) {
            dxAdd(cRed, 0, "Not available in Sinnoh by itself.", NULL);
            dxAdd(cDim, 0, "See OTHER GAMES (L/R) for where else to get it.", NULL);
        }
    }
}
#define DEXOBT_FILE "romfs:/dexobt.bin"
static u8 *dxObt = NULL;

static const u8 *dxLocStr[600];

static const u8 *dxObtBody = NULL, *dxObtOff = NULL;

static int dxObtN = 0, dxSortMode = 0;

static const char *const dxGameName[5] = { "Platinum", "Emerald", "FireRed", "LeafGreen", "Event" };

static const char *const dxGameShort[5] = { "Pt", "E", "FR", "LG", "Ev" };

static const char *const dxObtMeth[14] = { "Grass", "Grass (day)", "Grass (night)", "Swarm", "PokeRadar", "Surf", "Old Rod", "Good Rod", "Super Rod", "Rock Smash", "Honey Tree", "Trophy Garden", "Great Marsh", "" };

static int dxEntryEffort(int g, int m) {
    static const unsigned char mc[14] = { 0, 1, 1, 3, 3, 1, 2, 2, 2, 2, 3, 3, 2, 2 };
    int base = g == 0 ? 20 : g == 4 ? 70 : 30;
    return base + mc[m > 13 ? 13 : m];
}

static const u8 *dxObtList(int sp, int *n) {
    const u8 *o = dxObtOff + 4 * (sp - 1);
    const u8 *p = dxObtBody + (o[0] | (o[1] << 8) | (o[2] << 16) | ((size_t)o[3] << 24));
    *n = p[0] | (p[1] << 8);
    return p + 2;
}

static void dxObtLoad(void) {
    FILE *f = fopen(DEXOBT_FILE, "rb");
    if (!f) return;
    fseek(f, 0, SEEK_END); long n = ftell(f); fseek(f, 0, SEEK_SET);
    u8 *b = (u8 *)malloc((size_t)n);
    if (!b || fread(b, 1, (size_t)n, f) != (size_t)n || memcmp(b, "DOB1", 4) != 0) { fclose(f); free(b); return; }
    fclose(f);
    int nl = b[4] | (b[5] << 8);
    u32 sl = (u32)(b[6] | (b[7] << 8) | (b[8] << 16) | ((u32)b[9] << 24));
    if (nl > 600) { free(b); return; }
    const u8 *p = b + 10;
    for (int i = 0; i != nl; i++) { dxLocStr[i] = p; p += 1 + p[0]; }
    dxObtOff = b + 10 + sl; dxObtBody = dxObtOff + 4 * 493; dxObt = b; dxObtN = nl;
}

static void dxEffort(void) {
    for (int i = 0; i != 495; i++) dxEff[i] = 255;
    for (int i = 0; i != NUM_MAPENC; i++) if (mapEnc[i].sp >= 1 && mapEnc[i].sp <= 493) dxEff[mapEnc[i].sp] = 10;
    for (int sp = 1; sp <= 493; sp++) if (dxEff[sp] > 11 && dxWalkerHas(sp)) dxEff[sp] = 11;
    if (dxObt) for (int sp = 1; sp <= 493; sp++) {
        int n; const u8 *e = dxObtList(sp, &n);
        for (int i = 0; i != n; i++) { int ef = dxEntryEffort(e[6 * i], e[6 * i + 1]); if (ef < dxEff[sp]) dxEff[sp] = (unsigned char)ef; }
    }
    for (int pass = 0; pass != 8; pass++) {
        for (int sp = 1; sp <= 493; sp++) {
            if (dxEff[sp] == 255) continue;
            int ne; const u8 *e = dxEvos(dxRec(sp), &ne);
            for (int i = 0; i != ne; i++) {
                int t = dxRd16(e);
                if (t >= 1 && t <= 493) { int c = dxEff[sp] + 2 + (!strncmp((const char *)e + 3, "Trade", 5) ? 3 : 0); if (c < dxEff[t]) dxEff[t] = (unsigned char)(c > 254 ? 254 : c); }
                e += 3 + e[2];
            }
        }
        for (int sp = 1; sp <= 493; sp++) {          /* a baby is bred from its evolved form */
            if (dxPre[sp]) continue;
            int ne; const u8 *e = dxEvos(dxRec(sp), &ne);
            for (int i = 0; i != ne; i++) { int t = dxRd16(e); if (t >= 1 && t <= 493 && dxEff[t] != 255 && dxEff[t] + 3 < dxEff[sp] && dxEff[sp] > 10) dxEff[sp] = (unsigned char)(dxEff[t] + 3); e += 3 + e[2]; }
        }
    }
}

static const char *dxEffortLabel(int e) {
    return e <= 12 ? "this game" : e <= 19 ? "this game (evolve or breed)" : e <= 29 ? "Platinum, then trade" : e <= 39 ? "GBA game, Pal Park, then trade" : e <= 69 ? "other game" : e < 255 ? "event only" : "unknown";
}

static const char *dxHowLabel(int sp) {
    int b = dxHowBits(sp), e = dxEff[sp];
    if (b & 1) return "Wild in Sinnoh";
    if (b & 2) return dxOneTime(sp) ? "Static encounter (one chance)" : "Static encounter";
    if (b & 4) return "Gift";
    if (b & 8) return "In-game trade";
    if (b & 16) return "Roaming";
    if (b & 32) return "Event (Ranger)";
    if (b & 64) return "Pokewalker course";
    if (dxPre[sp] && e <= 19) return "Must evolve";
    if (e >= 12 && e <= 19) return "Breed from an Egg";
    return dxEffortLabel(e);
}

typedef struct { int ef, g, m, lo, hi, loc; } DxSrc;

static int dxCmp0(const void *a, const void *b) { const DxSrc *x = a, *y = b; return x->g != y->g ? x->g - y->g : x->m != y->m ? x->m - y->m : x->loc - y->loc; }

static int dxCmp1(const void *a, const void *b) { const DxSrc *x = a, *y = b; return x->ef != y->ef ? x->ef - y->ef : x->g != y->g ? x->g - y->g : x->loc - y->loc; }

static void dxBuildOther(void) {
    char l[128];
    int e = dxEff[dxSel];
    dxAdd(cGold, 1, "EASIEST WAY TO GET IT", NULL);
    dxAdd(e <= 19 ? cGC : e >= 70 ? cRed : cText, 0, dxHowLabel(dxSel), NULL);
    if (dxEff[dxSel] <= 10) dxAdd(cDim, 0, "See WHERE (DPPt) for the places and how.", NULL);
    int pre = dxPre[dxSel];
    if (pre) {
        int ne; const u8 *ev = dxEvos(dxRec(pre), &ne);
        for (int i = 0; i != ne; i++) {
            if (dxRd16(ev) == dxSel) { char tx[48]; int n = ev[2]; memcpy(tx, ev + 3, n < 47 ? n : 47); tx[n < 47 ? n : 47] = 0; snprintf(l, sizeof l, "Evolve %s: %s", dexNameOf(pre), tx); dxAdd(cText, 0, l, NULL); }
            ev += 3 + ev[2];
        }
    } else {
        int ne; const u8 *ev = dxEvos(dxRec(dxSel), &ne);
        if (ne && dxEff[dxSel] > 10 && dxEff[dxSel] < 255) { int t = dxRd16(ev); snprintf(l, sizeof l, "Hatch from an Egg of %s", dexNameOf(t)); dxAdd(cText, 0, l, NULL); }
    }
    DxSrc src[200]; int ns = 0, n = 0;
    if (dxObt) {
        const u8 *p = dxObtList(dxSel, &n);
        for (int i = 0; i != n && ns < 200; i++) { src[ns].g = p[6 * i]; src[ns].m = p[6 * i + 1]; src[ns].lo = p[6 * i + 2]; src[ns].hi = p[6 * i + 3]; src[ns].loc = dxRd16(p + 6 * i + 4); src[ns].ef = dxEntryEffort(src[ns].g, src[ns].m); ns++; }
    }
    qsort(src, (size_t)ns, sizeof src[0], dxSortMode ? dxCmp1 : dxCmp0);
    dxAdd(cGold, 1, dxSortMode ? "OTHER GAMES: least effort first (X: by game)" : "OTHER GAMES: by game (X: least effort)", NULL);
    if (!ns) dxAdd(cDim, 0, "Not found in the games checked.", NULL);
    int lastg = -1;
    for (int i = 0; i != ns; i++) {
        const DxSrc *s = &src[i];
        if (!dxSortMode && s->g != lastg) { dxAdd(cCyan, 1, dxGameName[s->g], s->g == 0 ? "trade to DPPt" : s->g == 4 ? "" : "Pal Park, then trade"); lastg = s->g; }
        const u8 *loc = dxLocStr[s->loc];
        char nm[80]; memcpy(nm, loc + 1, loc[0] < 79 ? loc[0] : 79); nm[loc[0] < 79 ? loc[0] : 79] = 0;
        char rt[40];
        if (s->m == 13) rt[0] = 0;
        else if (s->lo && s->lo != s->hi) snprintf(rt, sizeof rt, "%s Lv %d-%d", dxObtMeth[s->m], s->lo, s->hi);
        else if (s->lo) snprintf(rt, sizeof rt, "%s Lv %d", dxObtMeth[s->m], s->lo);
        else snprintf(rt, sizeof rt, "%s", dxObtMeth[s->m]);
        if (dxSortMode) snprintf(l, sizeof l, "[%s] %s", dxGameShort[s->g], nm); else snprintf(l, sizeof l, "%s", nm);
        dxAdd(s->g == 4 ? cRed : cText, 0, l, "%s", rt);
    }
}

/* ================= Pokedex engine: list, filters, marks, Move Dex, Ability Dex and the save-data features ================= */
static const char *const dxPageName[8] = { "INFO", "MATCHUPS", "LEVEL UP", "EGG, TM, HM", "BREEDING", "EVOLUTION", "WHERE (DPPt)", "OTHER GAMES" };

#define DX_NP 8
/* The detail view is one list: every page is a section that A folds or unfolds. Only INFO starts open. */
static int dxFlat = 1, dxSecInit = 0;

static unsigned char dxSecOpen[DX_NP];

static void dxBuild(void) {
    dxN = 0;
    if (!dxFlat) { dxBuildPg(); dxCurFix(); return; }
    int save = dxPage;
    for (int sc = 0; sc != DX_NP; sc++) {
        int h = dxN;
        dxAct = 9; dxActId = sc;
        dxAdd(cCyan, 2, "", NULL);
        dxPage = sc; dxBuildPg();
        int cnt = dxN - h - 1;
        if (!dxSecInit) dxSecOpen[sc] = (unsigned char)(sc == 0);
        if (h < DX_MAXROWS && dxr[h].act == 9) {
            snprintf(dxr[h].l, sizeof dxr[h].l, "%s %s  (%d)", dxSecOpen[sc] ? "-" : "+", dxPageName[sc], cnt);
            snprintf(dxr[h].r, sizeof dxr[h].r, "%s", dxSecOpen[sc] ? "A: collapse" : "A: expand");
        }
        if (!dxSecOpen[sc]) dxN = h + 1;
    }
    dxSecInit = 1; dxPage = save;
    dxCurFix();
}

/* the section the cursor row belongs to */
static int dxCurSec(void) {
    for (int k = dxCur < dxN ? dxCur : dxN - 1; k >= 0; k--) if (dxr[k].act == 9 && dxr[k].hdr == 2) return dxr[k].id;
    return 0;
}

static const unsigned short dxJoSp[256] = {152,153,154,155,156,157,158,159,160,16,17,18,21,22,163,164,19,20,161,162,172,25,26,10,11,12,13,14,15,165,166,167,168,74,75,76,41,42,169,173,35,36,174,39,40,175,176,27,28,23,24,206,179,180,181,194,195,92,93,94,201,95,208,69,70,71,187,188,189,46,47,60,61,62,186,129,130,118,119,79,80,199,43,44,45,182,96,97,63,64,65,132,204,205,29,30,31,32,33,34,193,469,191,192,102,103,185,202,48,49,123,212,127,214,109,110,88,89,81,82,100,101,190,424,209,210,37,38,58,59,234,183,184,50,51,56,57,52,53,54,55,66,67,68,236,106,107,237,203,128,241,240,126,238,124,239,125,122,235,83,177,178,211,72,73,98,99,213,120,121,90,91,222,223,224,170,171,86,87,108,463,114,465,133,134,135,136,196,197,116,117,230,207,225,220,221,473,216,217,231,232,226,227,84,85,77,78,104,105,115,111,112,198,228,229,218,219,215,200,137,233,113,242,131,138,139,140,141,142,143,1,2,3,4,5,6,7,8,9,144,145,146,243,244,245,147,148,149,246,247,248,249,250,150,151,251};

static int dxRegion = 0;
   /* 0 National dex, 1 HGSS (Johto) dex */
static short dxJoNo[494];

static int dxCount(void) { return dxRegion ? 256 : 493; }

static int dxSpAt(int pos) { return dxRegion ? dxJoSp[pos - 1] : pos; }

static int dxPosOf(int sp) {
    if (!dxRegion) return sp;
    if (!dxJoNo[151] && !dxJoNo[1]) for (int i = 0; i != 256; i++) dxJoNo[dxJoSp[i]] = (short)(i + 1);
    return dxJoNo[sp];
}

static int dxNo(int sp) { return dxRegion ? dxPosOf(sp) : sp; }

static short dxList[500];

static int dxLN = 0;

static char dxTopL[8][90];

static int dxTopN = 0;

static void dxTop(const char *fmt, ...) {
    if (dxTopN >= 8) return;
    va_list ap; va_start(ap, fmt); vsnprintf(dxTopL[dxTopN++], sizeof dxTopL[0], fmt, ap); va_end(ap);
}

/* ---- marks (checklist) and settings ---- */
#define DX_MARKS SAVE_DIR "/dexmarks.cfg"
static u8 dxMark[494];
            /* bit 0 want to catch, bit 1 on my team */
static int dxMyVer = 0;
           /* 0 either, 1 HeartGold, 2 SoulSilver */
static int dxMarksLoaded = 0;

static void dxMarksLoad(void) {
    if (dxMarksLoaded) return;
    dxMarksLoaded = 1;
    FILE *f = fopen(DX_MARKS, "rb");
    if (!f) return;
    int v = fgetc(f);
    if (v >= 0 && v <= 2) dxMyVer = v;
    if (fread(dxMark + 1, 1, 493, f) != 493) memset(dxMark, 0, sizeof dxMark);
    for (int i = 0; i != 494; i++) dxMark[i] &= 3;
    fclose(f);
}

static void dxMarksSave(void) {
    FILE *f = fopen(DX_MARKS, "wb");
    if (!f) return;
    fputc(dxMyVer, f); fwrite(dxMark + 1, 1, 493, f); fclose(f);
}

static int dxCaught(int sp) { if (!svGen || sp < 1 || sp > 493) return 0; int i = sp - 1; return (svGen[HG_DEX + 4 + (i >> 3)] >> (i & 7)) & 1; }

static int dxSeen(int sp) { if (!svGen || sp < 1 || sp > 493) return 0; int i = sp - 1; return (svGen[HG_DEX + 4 + 0x40 + (i >> 3)] >> (i & 7)) & 1; }

static const char *const dxFiltName[29] = { "All", "Normal", "Fighting", "Flying", "Poison", "Ground", "Rock", "Bug", "Ghost", "Steel", "Fire", "Water", "Grass", "Electric", "Psychic", "Ice", "Dragon", "Dark",
    "Diamond exclusives", "Pearl exclusives", "Wild in Sinnoh", "Not found in Sinnoh", "Want to catch", "On my team",
    "Not caught", "Caught", "Seen, not caught", "Catchable now", "Needs evolve or trade" };

static int dxFiltCount(void) { return dxSave ? 29 : 24; }

/* is this Pokemon found in the wild of my version (any time, any place)? */
static int dxWildMine(int sp) {
    for (int i = 0; i != NUM_MAPENC; i++) {
        if (mapEnc[i].sp != sp) continue;
        int v = mapEnc[i].vt & 3;
        if (!dxMyVer || !v || v == dxMyVer) return 1;
    }
    return 0;
}

/* can it be caught right now: version, time of day, badges (Kanto after 8 badges, Surf after the Fog Badge) */
static int dxCatchNow(int sp) {
    if (!svGen) return 0;
    int jb = svGen[0x7E], nb = 0;
    for (int i = 0; i != 8; i++) nb += (jb >> i) & 1;
    int band = todNow(), bit = band == 1 ? 1 : band == 4 ? 4 : 2;
    for (int li = 0; li != NUM_MAPLOC; li++) {
        const MapLoc *L = &mapLoc[li];
        if (L->region && nb < 8) continue;
        for (int i = L->first; i != L->first + L->n; i++) {
            const MapEnc *e = &mapEnc[i];
            if (e->sp != sp || e->cond) continue;
            int v = e->vt & 3, tm = e->vt >> 2;
            if (dxMyVer && v && v != dxMyVer) continue;
            if (tm && tm != 7 && !(tm & bit)) continue;
            if (e->method == 1 && !((jb >> 3) & 1)) continue;
            return 1;
        }
    }
    return 0;
}

/* what a Pokemon the save has not caught needs: 0 nothing special (catch it), 1 evolve now, 2 trade-evolve now, 3 get the earlier stage first, 4 trade from the other version, 5 breed, 6 other game or event */
static int dxNeedCat(int sp) {
    if (dxCaught(sp) || dxWildMine(sp)) return 0;
    int pre = dxPre[sp];
    if (pre) {
        if (!dxCaught(pre)) return 3;
        int ne; const u8 *e = dxEvos(dxRec(pre), &ne);
        for (int i = 0; i != ne; i++) { if (dxRd16(e) == sp) return !strncmp((const char *)e + 3, "Trade", 5) ? 2 : 1; e += 3 + e[2]; }
        return 1;
    }
    if (dxVersion(sp) != 0) return 4;
    return dxEff[sp] >= 12 && dxEff[sp] <= 19 ? 5 : 6;
}

static int dxPass(int sp) {
    int f = dxFilt;
    if (f == 0) return 1;
    const u8 *r = dxRec(sp);
    if (f <= 17) { int t = dxAtkTypes[f - 1]; return r[6] == t || r[7] == t; }
    switch (f) {
        case 18: return dxVersion(sp) == 1;
        case 19: return dxVersion(sp) == 2;
        case 20: return dxVersion(sp) != 0;
        case 21: return dxVersion(sp) == 0;
        case 22: return dxMark[sp] & 1;
        case 23: return dxMark[sp] & 2;
        case 24: return !dxCaught(sp);
        case 25: return dxCaught(sp);
        case 26: return dxSeen(sp) && !dxCaught(sp);
        case 27: return !dxCaught(sp) && dxCatchNow(sp);
        case 28: { int c = dxNeedCat(sp); return c >= 1 && c <= 4; }
        default: return 1;
    }
}

static void dxRebuildList(void) {
    dxLN = 0;
    for (int pos = 1; pos <= dxCount(); pos++) { int sp = dxSpAt(pos); if (dxPass(sp)) dxList[dxLN++] = (short)sp; }
}

static int dxIdx(int sp) { for (int i = 0; i != dxLN; i++) if (dxList[i] == sp) return i + 1; return 0; }

static void dxListFix(void) {
    int pos = dxIdx(dxSel);
    if (!pos) { if (dxLN) { dxSel = dxList[0]; pos = 1; } else pos = 1; }
    if (pos < dxScr) dxScr = pos;
    if (pos >= dxScr + 11) dxScr = pos - 10;
    if (dxScr < 1) dxScr = 1;
}

/* ---- navigation stack ---- */
typedef struct { short aux, id, cur, scr, sel, detail, page, pgscr, lscr, sec; } DxNav;

static DxNav dxStk[8];

static int dxSP = 0;

static void dxBuildAux(void);

static void dxPush(void) {
    if (dxSP == 8) { memmove(dxStk, dxStk + 1, 7 * sizeof dxStk[0]); dxSP = 7; }
    DxNav *n = &dxStk[dxSP++];
    n->aux = (short)dxAux; n->id = (short)dxAuxId; n->cur = (short)dxCur; n->scr = (short)dxPgScr; n->sel = (short)dxSel;
    n->detail = (short)dxDetail; n->page = (short)dxPage; n->pgscr = (short)dxPgScr; n->lscr = (short)dxScr;
    n->sec = 0; for (int i = 0; i != DX_NP; i++) n->sec = (short)(n->sec | (dxSecOpen[i] << i));
}

static void dxPop(void) {
    if (!dxSP) return;
    DxNav *n = &dxStk[--dxSP];
    dxAux = n->aux; dxAuxId = n->id; dxSel = n->sel; dxDetail = n->detail; dxPage = n->page; dxScr = n->lscr;
    dxCur = n->cur; dxPgScr = n->scr;
    for (int i = 0; i != DX_NP; i++) dxSecOpen[i] = (unsigned char)((n->sec >> i) & 1);
    dxSecInit = 1;
    if (dxAux) dxBuildAux(); else if (dxDetail) dxBuild();
}

static void dxGo(int aux, int id) { dxPush(); dxAux = aux; dxAuxId = id; dxCur = 0; dxPgScr = 0; dxBuildAux(); }

static void dxGoSp(int sp) { dxPush(); dxAux = 0; dxSel = sp; dxSlot = 0; dxDetail = 1; dxPage = 0; dxCur = 0; dxPgScr = 0; dxSecInit = 0; dxBuild(); }

static void dxApplyFilter(int f) {
    dxSP = 0; dxAux = 0; dxDetail = 0; dxFilt = f;
    dxRebuildList();
    dxScr = 1;
    if (dxLN) dxSel = dxList[0];
    dxListFix();
}

static void dxCurFix(void) {
    if (dxCur >= dxN) dxCur = dxN - 1;
    if (dxCur < 0) dxCur = 0;
    if (dxCur < dxPgScr) dxPgScr = dxCur;
    if (dxCur >= dxPgScr + 11) dxPgScr = dxCur - 10;
    int mx = dxN > 11 ? dxN - 11 : 0;
    if (dxPgScr > mx) dxPgScr = mx;
    if (dxPgScr < 0) dxPgScr = 0;
}

/* ---- party and boxes: what the save really holds ---- */
static void dxOwned(u8 *own) {
    memset(own, 0, 494);
    if (!svGen) return;
    int n = svGen[0x94]; if (n > 6) n = 6;
    for (int i = 0; i != n; i++) { Mon m; if (pk4Decode(svGen + 0x98 + 236 * i, 1, &m) && !m.egg && m.species >= 1 && m.species <= 493) own[m.species] = (u8)(own[m.species] < 250 ? own[m.species] + 1 : 250); }
    if (svBoxOk && svSto) for (int b = 0; b != 18; b++) for (int s = 0; s != 30; s++) { Mon m; if (pk4Decode(svSto + b * 0x1000 + s * 136, 0, &m) && !m.egg && m.species >= 1 && m.species <= 493) own[m.species] = (u8)(own[m.species] < 250 ? own[m.species] + 1 : 250); }
}

/* ---- search by typing ---- */
static int dxAskText(const char *hint, char *buf, size_t n) {
    SwkbdState kb;
    swkbdInit(&kb, SWKBD_TYPE_WESTERN, 2, (int)n - 1);
    swkbdSetHintText(&kb, hint);
    swkbdSetValidation(&kb, SWKBD_NOTEMPTY_NOTBLANK, 0, 0);
    buf[0] = 0;
    return swkbdInputText(&kb, buf, n) == SWKBD_BUTTON_CONFIRM && buf[0];
}

static int dxNameMatch(const char *nm, const char *q) {   /* 2 starts with, 1 contains, 0 no */
    size_t n = strlen(q);
    if (!strncasecmp(nm, q, n)) return 2;
    for (const char *p = nm; *p; p++) if (!strncasecmp(p, q, n)) return 1;
    return 0;
}

static int dxFindSpecies(const char *q) {
    int best = 0, bs = 0;
    for (int sp = 1; sp <= 493; sp++) { int m = dxNameMatch(dexNameOf(sp), q); if (m > bs) { bs = m; best = sp; if (m == 2) break; } }
    return best;
}

static void dxSearchSpecies(const char *q) {
    int sp = dxFindSpecies(q);
    if (!sp) return;
    if (!dxIdx(sp)) { dxFilt = 0; dxRebuildList(); }
    dxSel = sp; dxSlot = 0; dxScr = 1; dxListFix();
}

/* ---- move and ability ordering ---- */
static short dxMvOrd[467], dxAbOrd[123];

static int dxOrdDone = 0;

static int dxCmpMv(const void *a, const void *b) { return strcasecmp(moveNames[*(const short *)a], moveNames[*(const short *)b]); }

static int dxCmpAb(const void *a, const void *b) { return strcasecmp(abilityNames[*(const short *)a], abilityNames[*(const short *)b]); }

static void dxOrdInit(void) {
    if (dxOrdDone) return;
    dxOrdDone = 1;
    for (int i = 0; i != 467; i++) dxMvOrd[i] = (short)(i + 1);
    for (int i = 0; i != 123; i++) dxAbOrd[i] = (short)(i + 1);
    qsort(dxMvOrd, 467, sizeof dxMvOrd[0], dxCmpMv);
    qsort(dxAbOrd, 123, sizeof dxAbOrd[0], dxCmpAb);
}

static void dxMvStats(char *o, size_t n, int mv) {
    const u8 *m = dxMoveTab() + 5 * mv;
    char pw[8], ac[8];
    if (m[2]) snprintf(pw, sizeof pw, "%d", m[2]); else snprintf(pw, sizeof pw, "-");
    if (m[3]) snprintf(ac, sizeof ac, "%d", m[3]); else snprintf(ac, sizeof ac, "-");
    snprintf(o, n, "%s %s %s %s %dpp", dxTypeName[m[0] > 17 ? 9 : m[0]], dxCatName[m[1] > 2 ? 2 : m[1]], pw, ac, m[4]);
}

/* ---- aux pages ---- */
static char dxAuxTitle[48];

static void dxBuildMenu(void) {
    snprintf(dxAuxTitle, sizeof dxAuxTitle, "POKEDEX MENU");
    int sp = dxSel;
    dxAct = 10; dxAdd(cText, 0, "Search by name", NULL);
    dxAct = 11; dxAdd(cText, 0, "Filter the list", "%s", dxFiltName[dxFilt]);
    dxAct = 12; dxAdd(cText, 0, (dxMark[sp] & 1) ? "Remove from the catch checklist" : "Add to the catch checklist", "%s", dexNameOf(sp));
    dxAct = 13; dxAdd(cText, 0, (dxMark[sp] & 2) ? "Take off my team" : "Put on my team", "%s", dexNameOf(sp));
    dxAct = 14; dxAdd(cText, 0, "Move Dex", NULL);
    dxAct = 15; dxAdd(cText, 0, "Ability Dex", NULL);
    dxAct = 16; dxAdd(cText, 0, "Catch checklist", NULL);
    dxAct = 17; dxAdd(cText, 0, "My game version", "%s", dxMyVer == 1 ? "Diamond" : dxMyVer == 2 ? "Pearl" : "not set");
    if (dxSave) {
        dxAct = 18; dxAdd(cGC, 0, "Completion", NULL);
        dxAct = 19; dxAdd(cGC, 0, "What can I catch now", NULL);
        dxAct = 20; dxAdd(cGC, 0, "Needed from trade or evolution", NULL);
        dxAct = 21; dxAdd(cGC, 0, "Living Dex guide", NULL);
    }
}

static void dxBuildFilterMenu(void) {
    snprintf(dxAuxTitle, sizeof dxAuxTitle, "FILTER");
    for (int f = 0; f != dxFiltCount(); f++) { dxAct = 40 + f; dxAdd(f == dxFilt ? cGold : cText, 0, dxFiltName[f], f == dxFilt ? "(on)" : NULL); }
}

static void dxBuildMoveList(void) {
    dxOrdInit();
    int n = 0;
    for (int i = 0; i != 467; i++) {
        int mv = dxMvOrd[i];
        const u8 *m = dxMoveTab() + 5 * mv;
        if (dxMvType >= 0 && m[0] != dxMvType) continue;
        char st[40]; dxMvStats(st, sizeof st, mv);
        dxAct = 1; dxActId = mv; dxAdd(cText, 0, moveNames[mv], "%s", st);
        n++;
    }
    snprintf(dxAuxTitle, sizeof dxAuxTitle, "MOVE DEX: %s (%d)", dxMvType < 0 ? "all" : dxTypeName[dxMvType], n);
}

static void dxBuildAbilList(void) {
    dxOrdInit();
    for (int i = 0; i != 123; i++) { int a = dxAbOrd[i]; dxAct = 2; dxActId = a; dxAdd(cText, 0, abilityNames[a], NULL); }
    snprintf(dxAuxTitle, sizeof dxAuxTitle, "ABILITY DEX (123)");
}

static void dxBuildMoveDet(int mv) {
    if (mv < 1 || mv > 467) return;
    const u8 *m = dxMoveTab() + 5 * mv;
    snprintf(dxAuxTitle, sizeof dxAuxTitle, "%s", moveNames[mv]);
    dxTopN = 0;
    dxTop("%s", moveNames[mv]);
    dxTop("Type: %s     Category: %s", dxTypeName[m[0] > 17 ? 9 : m[0]], m[1] == 0 ? "Physical" : m[1] == 1 ? "Special" : "Status");
    { char pw[8], ac[8]; if (m[2]) snprintf(pw, sizeof pw, "%d", m[2]); else snprintf(pw, sizeof pw, "-"); if (m[3]) snprintf(ac, sizeof ac, "%d", m[3]); else snprintf(ac, sizeof ac, "-");
      dxTop("Power: %s     Accuracy: %s     PP: %d", pw, ac, m[4]); }
    dxAdd(cGold, 1, "DESCRIPTION", NULL);
    dxWrap(cText, dxFlvTxt(2, mv), 52);
    const u8 *tm = dxTmList();
    int tmi = -1;
    for (int i = 0; i != 100; i++) if (dxRd16(tm + 2 * i) == mv) tmi = i;
    if (tmi >= 0) { char t[24]; if (tmi < 92) snprintf(t, sizeof t, "TM%02d", tmi + 1); else snprintf(t, sizeof t, "HM%02d", tmi - 91); dxAdd(cText, 0, "Taught by", "%s", t); }
    for (int pass = 0; pass != 3; pass++) {
        int hdr = dxN, n = 0;
        dxAdd(cGold, 1, pass == 0 ? "LEARNED BY LEVEL UP" : pass == 1 ? "LEARNED BY TM / HM" : "LEARNED BY BREEDING (EGG MOVE)", NULL);
        for (int sp = 1; sp <= 493; sp++) {
            const u8 *r = dxRec(sp);
            char rt[40] = "";
            int has = 0;
            if (pass == 0) { int c; const u8 *p = dxLvlMoves(r, &c); for (int i = 0; i != c; i++) if (dxRd16(p + 3 * i) == mv) { size_t k = strlen(rt); snprintf(rt + k, sizeof rt - k, "%sLv %d", k ? ", " : "", p[3 * i + 2]); has = 1; } }
            else if (pass == 1) { if (tmi >= 0 && ((r[24 + tmi / 8] >> (tmi % 8)) & 1)) has = 1; }
            else { int c; const u8 *p = dxEggMoves(r, &c); for (int i = 0; i != c; i++) if (dxRd16(p + 2 * i) == mv) has = 1; }
            if (!has) continue;
            char l[56]; snprintf(l, sizeof l, "#%03d  %s", sp, dexNameOf(sp));
            dxAct = 3; dxActId = sp;
            dxAdd(dxSave && dxCaught(sp) ? cGC : cText, 0, l, "%s", rt);
            n++;
        }
        if (!n) { dxN = hdr; continue; }
        snprintf(dxr[hdr].r, sizeof dxr[hdr].r, "%d", n);
    }
}

static void dxBuildAbilDet(int ab) {
    if (ab < 1 || ab > 123) return;
    snprintf(dxAuxTitle, sizeof dxAuxTitle, "%s", abilityNames[ab]);
    dxTopN = 0;
    dxTop("%s", abilityNames[ab]);
    dxAdd(cGold, 1, "DESCRIPTION", NULL);
    dxWrap(cText, dxFlvTxt(3, ab), 52);
    int hdr = dxN, n = 0;
    dxAdd(cGold, 1, "POKEMON WITH THIS ABILITY", NULL);
    for (int sp = 1; sp <= 493; sp++) {
        const u8 *r = dxRec(sp);
        if (r[8] != ab && r[9] != ab) continue;
        char l[56]; snprintf(l, sizeof l, "#%03d  %s", sp, dexNameOf(sp));
        dxAct = 3; dxActId = sp;
        dxAdd(dxSave && dxCaught(sp) ? cGC : cText, 0, l, "%s", r[8] == ab && r[9] == ab ? "both" : r[8] == ab ? "ability 1" : "ability 2");
        n++;
    }
    snprintf(dxr[hdr].r, sizeof dxr[hdr].r, "%d", n);
}

static void dxBuildChecklist(void) {
    snprintf(dxAuxTitle, sizeof dxAuxTitle, "CATCH CHECKLIST");
    int want = 0, done = 0;
    for (int sp = 1; sp <= 493; sp++) if (dxMark[sp] & 1) { want++; if (dxCaught(sp)) done++; }
    dxTopN = 0;
    dxTop("Catch checklist");
    dxTop("%d on the list%s", want, dxSave ? "" : "");
    if (dxSave) dxTop("%d caught, %d still to find", done, want - done);
    dxTop("Add Pokemon with SELECT on the list or a page.");
    if (!want) { dxAdd(cDim, 0, "Nothing on the list yet.", NULL); dxAdd(cDim, 0, "Press SELECT on a Pokemon, then Add to the checklist.", NULL); return; }
    static u8 shown[494];
    memset(shown, 0, sizeof shown);
    for (int li = 0; li != NUM_MAPLOC; li++) {
        const MapLoc *L = &mapLoc[li];
        int hdr = -1;
        for (int sp = 1; sp <= 493; sp++) {
            if (!(dxMark[sp] & 1) || (dxSave && dxCaught(sp))) continue;
            for (int i = L->first; i != L->first + L->n; i++) {
                const MapEnc *e = &mapEnc[i];
                if (e->sp != sp) continue;
                if (hdr < 0) { hdr = dxN; dxAdd(cCyan, 1, L->name, NULL); }
                char l[56]; snprintf(l, sizeof l, "%s%s", dexNameOf(sp), (e->vt & 3) == 1 ? " (HG)" : (e->vt & 3) == 2 ? " (SS)" : "");
                dxAct = 3; dxActId = sp;
                dxAdd(cText, 0, l, "%s", mapMethodName[e->method]);
                shown[sp] = 1;
                break;
            }
        }
    }
    int hdr = -1;
    for (int sp = 1; sp <= 493; sp++) {
        if (!(dxMark[sp] & 1) || shown[sp] || (dxSave && dxCaught(sp))) continue;
        if (hdr < 0) { hdr = dxN; dxAdd(cCyan, 1, "Not found in the wild in Sinnoh", NULL); }
        dxAct = 3; dxActId = sp;
        dxAdd(cText, 0, dexNameOf(sp), "%s", dxHowLabel(sp));
    }
    if (dxSave && done) {
        dxAdd(cGold, 1, "ALREADY CAUGHT", "%d", done);
        for (int sp = 1; sp <= 493; sp++) if ((dxMark[sp] & 1) && dxCaught(sp)) { dxAct = 3; dxActId = sp; dxAdd(cGC, 0, dexNameOf(sp), "caught"); }
    }
}

static void dxBuildCompletion(void) {
    snprintf(dxAuxTitle, sizeof dxAuxTitle, "COMPLETION");
    int cj = 0, sj = 0, cn = 0, sn = 0;
    for (int sp = 1; sp <= 493; sp++) { int c = dxCaught(sp), s = dxSeen(sp) || c; cn += c; sn += s; }
    for (int i = 0; i != 256; i++) { int sp = dxJoSp[i], c = dxCaught(sp); cj += c; sj += dxSeen(sp) || c; }
    dxTopN = 0;
    dxTop("Pokedex completion");
    dxTop("HGSS (Johto) dex: %d / 256 caught  (%d%%)", cj, cj * 100 / 256);
    dxTop("National dex: %d / 493 caught  (%d%%)", cn, cn * 100 / 493);
    dxTop("Seen: %d Johto, %d National", sj, sn);
    dxAdd(cGold, 1, "DEXES", NULL);
    dxAdd(cj == 256 ? cCyan : cText, 0, "HGSS (Johto) dex", "caught %d / 256   seen %d", cj, sj);
    dxAdd(cn == 493 ? cCyan : cText, 0, "National dex", "caught %d / 493   seen %d", cn, sn);
    dxAdd(svGen && (svGen[0x81] & 2) ? cCyan : cDim, 0, "National Dex mode", "%s", svGen && (svGen[0x81] & 2) ? "unlocked" : "not yet");
    static const char *const rn[4] = { "Kanto", "Johto", "Hoenn", "Sinnoh" };
    static const int rs[4] = { 1, 152, 252, 387 }, re[4] = { 151, 251, 386, 493 };
    dxAdd(cGold, 1, "BY REGION", NULL);
    for (int r = 0; r != 4; r++) {
        int c = 0, s = 0;
        for (int sp = rs[r]; sp <= re[r]; sp++) { int cc = dxCaught(sp); c += cc; s += dxSeen(sp) || cc; }
        int tot = re[r] - rs[r] + 1;
        dxAdd(c == tot ? cCyan : cText, 0, rn[r], "caught %d / %d   seen %d", c, tot, s);
    }
    dxAdd(cGold, 1, "STILL TO DO", NULL);
    int sk = 0, nc = 0;
    for (int sp = 1; sp <= 493; sp++) { if (!dxCaught(sp)) { nc++; if (dxSeen(sp)) sk++; } }
    dxAct = 40 + 24; dxAdd(cText, 0, "Not caught yet", "%d   (open list)", nc);
    dxAct = 40 + 26; dxAdd(cText, 0, "Seen but not caught", "%d   (open list)", sk);
    dxAct = 40 + 27; dxAdd(cText, 0, "Catchable now", "(open list)", NULL);
    dxAct = 40 + 28; dxAdd(cText, 0, "Needs evolution or trade", "(open list)", NULL);
    if (svGen) {
        const unsigned char *d = svGen + HG_DEX + 4;
        int un = 0;
        for (int i = 0; i != 28; i++) un += d[0x104 + 4 + i] != 0xFF;
        unsigned dv = (unsigned)d[0x3F] | ((unsigned)d[0x7F] << 8);
        int deo = 0;
        for (int i = 0; i != 4; i++) deo += (int)((dv >> (i * 4)) & 15) != 15;
        dxAdd(cGold, 1, "FORMS SEEN", NULL);
        dxAdd(un >= 28 ? cCyan : cText, 0, "Unown", "%d / 28", un);
        dxAdd(deo >= 4 ? cCyan : cText, 0, "Deoxys", "%d / 4", deo);
        int f = dexFormCount(d, 0x334, 3, 6, 1);
        dxAdd(f >= 6 ? cCyan : cText, 0, "Rotom", "%d / 6", f);
        f = dexFormCount(d, 0x104 + 2, 2, 3, 0);
        dxAdd(f >= 3 ? cCyan : cText, 0, "Burmy", "%d / 3", f);
        f = dexFormCount(d, 0x104 + 3, 2, 3, 0);
        dxAdd(f >= 3 ? cCyan : cText, 0, "Wormadam", "%d / 3", f);
        f = dexFormCount(d, 0x334 + 6, 2, 3, 0);
        dxAdd(f >= 3 ? cCyan : cText, 0, "Pichu", "%d / 3", f);
    }
}

static void dxBuildNeeded(void) {
    snprintf(dxAuxTitle, sizeof dxAuxTitle, "TRADE OR EVOLVE");
    static const char *const hd[7] = { "", "READY TO EVOLVE (you have the earlier stage)", "READY TO TRADE-EVOLVE (you have the earlier stage)", "GET THE EARLIER STAGE FIRST", "TRADE FROM THE OTHER VERSION", "BREED (hatch from an Egg)", "OTHER GAMES OR EVENTS" };
    int cnt[7] = { 0 };
    for (int sp = 1; sp <= 493; sp++) cnt[dxNeedCat(sp)]++;
    dxTopN = 0;
    dxTop("Needed from trade or evolution");
    dxTop("%d can evolve now, %d need a trade evolution", cnt[1], cnt[2]);
    dxTop("%d need an earlier stage, %d from the other version", cnt[3], cnt[4]);
    dxTop("%d to breed, %d from other games or events", cnt[5], cnt[6]);
    if (!dxMyVer) dxAdd(cDim, 0, "Tip: set My game version in the menu (SELECT).", NULL);
    for (int c = 1; c != 7; c++) {
        if (!cnt[c]) continue;
        dxAdd(c <= 2 ? cGC : cGold, 1, hd[c], "%d", cnt[c]);
        for (int sp = 1; sp <= 493; sp++) {
            if (dxNeedCat(sp) != c) continue;
            char rt[40] = "";
            int pre = dxPre[sp];
            if (c <= 2 && pre) {
                int ne; const u8 *e = dxEvos(dxRec(pre), &ne);
                for (int i = 0; i != ne; i++) { if (dxRd16(e) == sp) { int n = e[2]; memcpy(rt, e + 3, n < 39 ? (size_t)n : 39); rt[n < 39 ? n : 39] = 0; break; } e += 3 + e[2]; }
            } else if (c == 3 && pre) snprintf(rt, sizeof rt, "needs %s", dexNameOf(pre));
            else if (c == 4) snprintf(rt, sizeof rt, "%s", dxVersion(sp) == 1 ? "Diamond only" : "Pearl only");
            else if (c >= 5) snprintf(rt, sizeof rt, "%s", dxHowLabel(sp));
            char l[56]; snprintf(l, sizeof l, "#%03d  %s", sp, dexNameOf(sp));
            dxAct = 3; dxActId = sp;
            dxAdd(cText, 0, l, "%s", rt);
        }
    }
    if (dxN == 0 || (dxN == 1 && !dxMyVer)) dxAdd(cCyan, 0, "Nothing needed. Everything is caught or wild.", NULL);
}

/* Living Dex: one of every Pokemon in the boxes, in National Dex order, 30 to a box */
static void dxBuildLiving(void) {
    snprintf(dxAuxTitle, sizeof dxAuxTitle, "LIVING DEX");
    u8 own[494];
    dxOwned(own);
    int have = 0, dup = 0, regNot = 0;
    for (int sp = 1; sp <= 493; sp++) { if (own[sp]) have++; if (own[sp] > 1) dup += own[sp] - 1; if (dxCaught(sp) && !own[sp]) regNot++; }
    dxTopN = 0;
    dxTop("Living Dex guide");
    dxTop("Stored in your party and boxes: %d / 493", have);
    dxTop("Still needed: %d     Spare duplicates: %d", 493 - have, dup);
    dxTop("Caught in the Pokedex but not stored: %d", regNot);
    dxAdd(cGold, 1, "WHAT IS A LIVING DEX", NULL);
    dxWrap(cDim, "One of every Pokemon kept in your boxes, in National Dex order. It needs 17 boxes of 30 (box 17 holds #481-#493). The plan below shows which boxes are done.", 52);
    dxAdd(cGold, 1, "BOX PLAN (A: open a box)", "%d / 493", have);
    for (int b = 0; b != 17; b++) {
        int lo = b * 30 + 1, hi = b * 30 + 30 > 493 ? 493 : b * 30 + 30, c = 0;
        for (int sp = lo; sp <= hi; sp++) c += own[sp] != 0;
        char l[56]; snprintf(l, sizeof l, "Box %d   #%03d - #%03d", b + 1, lo, hi);
        dxAct = 30; dxActId = b;
        dxAdd(c == hi - lo + 1 ? cCyan : c ? cText : cDim, 0, l, "%d / %d", c, hi - lo + 1);
    }
    /* easiest missing first */
    short ord[494]; int n = 0;
    for (int sp = 1; sp <= 493; sp++) if (!own[sp]) ord[n++] = (short)sp;
    for (int i = 1; i < n; i++) { short v = ord[i]; int j = i - 1; while (j >= 0 && (dxEff[ord[j]] > dxEff[v] || (dxEff[ord[j]] == dxEff[v] && ord[j] > v))) { ord[j + 1] = ord[j]; j--; } ord[j + 1] = v; }
    dxAdd(cGold, 1, "STILL NEEDED, EASIEST FIRST", "%d", n);
    for (int i = 0; i != n; i++) {
        int sp = ord[i];
        char l[56]; snprintf(l, sizeof l, "#%03d  %.40s", sp, (dexNameOf(sp) ? dexNameOf(sp) : "?"));
        dxAct = 3; dxActId = sp;
        dxAdd(dxCaught(sp) ? cText : cDim, 0, l, "%s", dxCaught(sp) && dxEff[sp] > 19 ? "registered, trade it back" : dxHowLabel(sp));
    }
    if (!n) dxAdd(cCyan, 0, "Living Dex complete!", NULL);
}

static void dxBuildBox(int b) {
    snprintf(dxAuxTitle, sizeof dxAuxTitle, "LIVING DEX BOX %d", b + 1);
    u8 own[494];
    dxOwned(own);
    int lo = b * 30 + 1, hi = b * 30 + 30 > 493 ? 493 : b * 30 + 30, c = 0;
    for (int sp = lo; sp <= hi; sp++) c += own[sp] != 0;
    dxTopN = 0;
    dxTop("Living Dex: box %d", b + 1);
    dxTop("#%03d - #%03d    %d / %d stored", lo, hi, c, hi - lo + 1);
    for (int sp = lo; sp <= hi; sp++) {
        char l[56]; snprintf(l, sizeof l, "%02d  #%03d  %.28s", sp - lo + 1, sp, (dexNameOf(sp) ? dexNameOf(sp) : "?"));
        dxAct = 3; dxActId = sp;
        dxAdd(own[sp] ? cGC : cText, 0, l, "%s", own[sp] ? (own[sp] > 1 ? "stored (+spare)" : "stored") : dxCaught(sp) ? "registered only" : dxHowLabel(sp));
    }
}

static void dxBuildAux(void) {
    dxN = 0; dxTopN = 0; dxAct = 0;
    switch (dxAux) {
        case 1: dxBuildMoveList(); break;
        case 2: dxBuildMoveDet(dxAuxId); break;
        case 3: dxBuildAbilList(); break;
        case 4: dxBuildAbilDet(dxAuxId); break;
        case 5: dxBuildMenu(); break;
        case 6: dxBuildFilterMenu(); break;
        case 7: dxBuildChecklist(); break;
        case 8: dxBuildCompletion(); break;
        case 9: dxBuildNeeded(); break;
        case 10: dxBuildLiving(); break;
        case 11: dxBuildBox(dxAuxId); break;
        default: break;
    }
    dxCurFix();
}

/* ---- opening and leaving ---- */
static void dxOpenCommon(void) {
    dxOpen = 1;
    dxMarksLoad();
    dxSP = 0; dxAux = 0; dxAuxId = 0; dxCur = 0;
}

static void dxOpenScreen(void) {
    dxFromSave = 0; dxSave = 0;
    dxOpenCommon();
    if (!dxLoad()) return;
    if (!dxObt) { dxObtLoad(); dxEffort(); }
    dxDetail = 0; dxSlot = 0;
    dxRebuildList(); dxListFix();
}

static void drawDexAuxTop(void);

static void drawDexTop(void) {
    C2D_TargetClear(topT, cBg);
    C2D_SceneBegin(topT); curScrW = 400;
    headerBar(25);
    if (!dxBin) { T(8, 1, 0.7f, cText, "POKEDEX"); TC(200, 110, 0.42f, cDim, "%s", dxErr); return; }
    if (dxAux && dxAux != 5 && dxAux != 6) { drawDexAuxTop(); return; }
    const u8 *r = dxRec(dxSel);
    T(8, 1, 0.7f, cText, "#%03d  %s", dxSel, dexNameOf(dxSel));
    if (dxRegion && dxPosOf(dxSel)) TR(392, 6, 0.45f, cGold, "HGSS dex #%03d", dxPosOf(dxSel));
    if ((dxFromSave || dxSave) && svGen) {
        int i0 = dxSel - 1, cg = (svGen[HG_DEX + 4 + (i0 >> 3)] >> (i0 & 7)) & 1, sn = (svGen[HG_DEX + 4 + 0x40 + (i0 >> 3)] >> (i0 & 7)) & 1;
        TR(392, 6, 0.45f, cg ? cGC : sn ? cGold : cDim, "%s", cg ? "CAUGHT" : sn ? "SEEN" : "NOT SEEN");
    }
    int slot = dxSlotCur();
    if (slot >= 0) dxLoadSprite(slot);
    float sx = 8;
    C2D_DrawRectSolid(sx, 30, Z_PANEL, 124, 124, cPanel);
    C2D_DrawRectSolid(sx + 130, 30, Z_PANEL, 124, 124, cPanel);
    if (dxTexOk) { dxDrawSprite(0, sx + 12, 36, 1.2f); dxDrawSprite(1, sx + 142, 36, 1.2f); }
    else TC(sx + 62, 85, 0.4f, cDim, "no picture");
    TC(sx + 62, 155, 0.4f, cText, "Normal");
    TC(sx + 192, 155, 0.4f, cGold, "Shiny");
    if (slot >= 0) {
        const char *lb = dxSlotLabel(slot);
        char cap[40];
        snprintf(cap, sizeof cap, "%s%s%s", lb, lb[0] ? " - " : "", dxBackView ? "Back" : "Front");
        TC(sx + 62, 167, 0.36f, cDim, "%s", cap);
        TC(sx + 192, 167, 0.36f, cDim, "%s", cap);
        if (dxDetail) TC(sx + 128, 178, 0.34f, cDim, "Y: next picture  (%d of %d)", dxPicIdx() + 1, dxSlotN[dxSel] * 2);
        else TC(sx + 128, 178, 0.34f, cDim, "%d pictures  (open the entry to browse)", dxSlotN[dxSel] * 2);
    }
    /* types */
    float tpx = 8;
    for (int i = 0; i != 2; i++) {
        if (i && r[7] == r[6]) break;
        int t = r[6 + i] > 17 ? 9 : r[6 + i];
        C2D_DrawRectSolid(tpx, 188, Z_PANEL, 64, 16, dxTypeCol(t));
        TC(tpx + 32, 189, 0.4f, RGB(255, 255, 255), "%s", dxTypeName[t]);
        tpx += 70;
    }
    if (dxMark[dxSel]) TR(392, 190, 0.42f, cGold, "%s%s", (dxMark[dxSel] & 1) ? "WANT " : "", (dxMark[dxSel] & 2) ? "TEAM" : "");
    int v = dxVersion(dxSel);
    if (v == 1) TF(8, 210, 0.42f, 250, cRed, "Diamond exclusive");
    else if (v == 2) TF(8, 210, 0.42f, 250, cGC, "Pearl exclusive");
    else if (v == 3) TF(8, 210, 0.4f, 250, cDim, "Wild in both versions");
    else TF(8, 210, 0.4f, 250, cDim, "Not found in the wild");
    TF(8, 224, 0.38f, 250, cGold, "How: %s", dxHowLabel(dxSel));
    /* base stats */
    int tot = 0;
    for (int i = 0; i != 6; i++) tot += r[i];
    T(268, 30, 0.4f, cGold, "BASE STATS");
    for (int i = 0; i != 6; i++) {
        float y = 50.0f + (float)i * 22;
        T(268, y, 0.36f, cDim, "%s", dxStatName[i]);
        TR(390, y, 0.4f, cText, "%d", r[i]);
        float w = (float)r[i] * 120.0f / 255.0f;
        C2D_DrawRectSolid(268, y + 14, Z_ROW, 122, 4, cPanel);
        C2D_DrawRectSolid(268, y + 14, Z_MARK, w, 4, r[i] >= 100 ? cGC : r[i] >= 60 ? cGold : cRed);
    }
    TR(390, 184, 0.4f, cText, "Total %d", tot);
}

static void dxDrawRows(void) {
    for (int i = 0; i != 11; i++) {
        int k = dxPgScr + i;
        if (k >= dxN) break;
        const DxRow *r = &dxr[k];
        float y = 27.0f + (float)i * 17;
        C2D_DrawRectSolid(0, y, Z_ROW, 320, 16, k == dxCur ? cCursor : (r->hdr ? cDark : ((i & 1) ? cRow : cPanel)));
        TF(6, y + 1, 0.38f, r->r[0] ? 190 : 306, r->hdr == 2 ? cCyan : r->hdr ? cGold : r->col, "%s", r->l);
        if (r->r[0]) TRF(314, y + 1, 0.36f, 150, r->hdr == 2 ? cCyan : r->hdr ? cGold : cDim, "%s", r->r);
    }
}

static void dxDrawWrap(float x, float y, float sc, u32 col, const char *txt, int w, int maxl) {
    int n = (int)strlen(txt), p = 0;
    for (int k = 0; p < n && k < maxl; k++) {
        int e = p + w;
        if (e >= n) e = n; else { while (e > p && txt[e] != ' ') e--; if (e == p) e = p + w; }
        char l[100]; int len = e - p; if (len > 98) len = 98;
        memcpy(l, txt + p, (size_t)len); l[len] = 0;
        TF(x, y + (float)k * 18, sc, 376, col, "%s", l);
        p = e; while (txt[p] == ' ') p++;
    }
}

static void drawDexAuxTop(void) {
    TF(8, 1, 0.6f, 380, cText, "%s", dxAuxTitle);
    if ((dxAux == 1 || dxAux == 3) && dxN) {
        int id = dxr[dxCur].id;
        if (dxAux == 1 && id > 0 && id < 468) {
            const u8 *m = dxMoveTab() + 5 * id;
            T(12, 34, 0.7f, cGold, "%s", moveNames[id]);
            C2D_DrawRectSolid(12, 66, Z_PANEL, 64, 16, dxTypeCol(m[0] > 17 ? 9 : m[0]));
            TC(44, 67, 0.4f, RGB(255, 255, 255), "%s", dxTypeName[m[0] > 17 ? 9 : m[0]]);
            T(86, 66, 0.45f, cText, "%s", m[1] == 0 ? "Physical" : m[1] == 1 ? "Special" : "Status");
            { char pw[8], ac[8]; if (m[2]) snprintf(pw, sizeof pw, "%d", m[2]); else snprintf(pw, sizeof pw, "-"); if (m[3]) snprintf(ac, sizeof ac, "%d", m[3]); else snprintf(ac, sizeof ac, "-");
              T(12, 90, 0.45f, cText, "Power %s   Accuracy %s   PP %d", pw, ac, m[4]); }
            dxDrawWrap(12, 116, 0.45f, cDim, dxFlvTxt(2, id), 58, 5);
        } else if (dxAux == 3 && id > 0 && id < 124) {
            T(12, 34, 0.7f, cGold, "%s", abilityNames[id]);
            dxDrawWrap(12, 76, 0.5f, cText, dxFlvTxt(3, id), 52, 5);
        }
    } else for (int i = 0; i != dxTopN; i++) TF(12, 38 + (float)i * 22, i ? 0.5f : 0.65f, 376, i ? cText : cGold, "%s", dxTopL[i]);
}

static void drawDexBottom(void) {
    C2D_DrawRectSolid(0, 0, Z_PANEL, 320, 24, cRed);
    if (!dxBin) { TC(160, 3, 0.5f, cText, "POKEDEX"); TF(8, 40, 0.42f, 304, cDim, "%s", dxErr); return; }
    if (dxAux) {
        TF(6, 3, 0.5f, 308, cText, "%s", dxAuxTitle);
        dxDrawRows();
        const char *h = dxAux == 1 ? "up/down  A: open  Y: type  SELECT: search  B: back"
                      : dxAux == 3 ? "up/down  A: open  SELECT: search  B: back"
                      : dxAux == 5 || dxAux == 6 ? "up/down: pick   A: choose   B: back"
                      : "up/down: scroll   A: open   B: back";
        TF(6, 216, 0.34f, 308, cDim, "%s", h);
        TF(6, 228, 0.34f, 308, cDim, "%d / %d", dxN ? dxCur + 1 : 0, dxN);
        return;
    }
    if (!dxDetail) {
        TF(4, 3, 0.46f, 312, cText, "%s%s", dxRegion ? "HGSS DEX" : "NATIONAL DEX", dxSave ? " (SAVE)" : "");
        if (dxFilt) TRF(316, 6, 0.38f, 150, cGold, "%s", dxFiltName[dxFilt]);
        if (!dxLN) TC(160, 100, 0.45f, cDim, "No Pokemon match this filter. Press Y.");
        for (int i = 0; i != 11; i++) {
            int idx = dxScr + i;
            if (idx < 1 || idx > dxLN) continue;
            int sp = dxList[idx - 1];
            float y = 27.0f + (float)i * 18;
            C2D_DrawRectSolid(2, y, Z_ROW, 316, 17, sp == dxSel ? cCursor : ((i & 1) ? cRow : cPanel));
            const u8 *r = dxRec(sp);
            float nx = 8;
            if (dxSave) {
                int c = dxCaught(sp), s = dxSeen(sp);
                if (c) C2D_DrawRectSolid(9, y + 4, Z_MARK, 9, 9, cGC);
                else if (s) { C2D_DrawRectSolid(9, y + 4, Z_MARK, 9, 9, cGold); C2D_DrawRectSolid(11, y + 6, Z_MARK + 0.01f, 5, 5, sp == dxSel ? cCursor : ((i & 1) ? cRow : cPanel)); }
                else C2D_DrawRectSolid(12, y + 7, Z_MARK, 3, 3, cDim);
                nx = 24;
            }
            TF(nx, y + 2, 0.4f, 190 - (nx - 8), sp == dxSel ? cText : (dxSave && !dxCaught(sp) ? cDim : cText), "#%03d  %s", dxNo(sp), dexNameOf(sp));
            if (dxMark[sp]) TR(216, y + 2, 0.4f, cGold, "%s%s", (dxMark[sp] & 1) ? "*" : "", (dxMark[sp] & 2) ? "T" : "");
            for (int t = 0; t != 2; t++) {
                if (t && r[7] == r[6]) break;
                int ty = r[6 + t] > 17 ? 9 : r[6 + t];
                C2D_DrawRectSolid(222.0f + (float)t * 46, y + 2, Z_MARK, 42, 13, dxTypeCol(ty));
                TC(243.0f + (float)t * 46, y + 2, 0.3f, RGB(255, 255, 255), "%.5s", dxTypeName[ty]);
            }
        }
        TF(4, 226, 0.34f, 312, cDim, "A: details  Y: filter  SELECT: menu  B: back");
        return;
    }
    int cs = dxFlat ? dxCurSec() : dxPage;
    TC(160, 3, 0.5f, cText, dxPageName[cs]);
    dxDrawRows();
    if (dxFlat) {
        TF(6, 216, 0.34f, 308, cDim, "A: open / expand  SELECT: menu%s%s  B: back", dxSlotN[dxSel] > 0 ? "  Y: pic" : "", cs == 7 ? "  X: sort" : "");
        TF(6, 228, 0.34f, 308, cDim, "up/down: scroll  left/right: +-10  %s", dxPageName[cs]);
    } else {
        TF(6, 216, 0.34f, 308, cDim, "L/R: page  A: open  SELECT: menu%s%s  B: back", dxSlotN[dxSel] > 0 ? "  Y: pic" : "", dxPage == 7 ? "  X: sort" : "");
        TF(6, 228, 0.34f, 308, cDim, "%d / %d  %s", dxPage + 1, DX_NP, dxPageName[dxPage]);
    }
}

static void dxMenuCmd(int c) {
    int sp = dxSel;
    char q[32];
    switch (c) {
        case 10: if (dxAskText("Pokemon name", q, sizeof q)) { dxSearchSpecies(q); dxSP = 0; dxAux = 0; dxDetail = 0; } break;
        case 11: dxGo(6, 0); dxCur = dxFilt; dxCurFix(); break;
        case 12: dxMark[sp] ^= 1; dxMarksSave(); if (dxFilt == 22) { dxRebuildList(); dxListFix(); } break;
        case 13: dxMark[sp] ^= 2; dxMarksSave(); if (dxFilt == 23) { dxRebuildList(); dxListFix(); } break;
        case 14: dxGo(1, 0); break;
        case 15: dxGo(3, 0); break;
        case 16: dxGo(7, 0); break;
        case 17: dxMyVer = (dxMyVer + 1) % 3; dxMarksSave(); dxRebuildList(); dxListFix(); break;
        case 18: dxGo(8, 0); break;
        case 19: dxApplyFilter(27); break;
        case 20: dxGo(9, 0); break;
        case 21: dxGo(10, 0); break;
        default: break;
    }
}

static void dxRowAct(void) {
    if (!dxN || dxCur < 0 || dxCur >= dxN) return;
    int a = dxr[dxCur].act, id = dxr[dxCur].id;
    if (a == 9 && dxr[dxCur].hdr == 2) {
        dxSecOpen[id] ^= 1; dxBuild();
        for (int k = 0; k != dxN; k++) if (dxr[k].act == 9 && dxr[k].hdr == 2 && dxr[k].id == id) { dxCur = k; break; }
        dxPgScr = dxCur; dxCurFix();
        return;
    }
    if (a == 1) dxGo(2, id);
    else if (a == 2) dxGo(4, id);
    else if (a == 3) dxGoSp(id);
    else if (a == 30) dxGo(11, id);
    else if (a >= 40 && a < 70) dxApplyFilter(a - 40);
    else if (a >= 10 && a <= 21) { dxPop(); dxMenuCmd(a); }
}

static void dxRowsMove(u32 rep) {
    if ((rep & KEY_DOWN) && dxN > 1 && dxCur >= dxN - 1) dxCur = -1;       /* past the last row: wrap to the top */
    if ((rep & KEY_UP) && dxN > 1 && dxCur <= 0) dxCur = dxN;              /* above the first row: wrap to the bottom */
    if (rep & KEY_DOWN) dxCur++;
    if (rep & KEY_UP) dxCur--;
    if (rep & KEY_RIGHT) dxCur += 10;
    if (rep & KEY_LEFT) dxCur -= 10;
    dxCurFix();
}

static void dxLeave(void) { dxOpen = 0; dxSave = 0; homeOpen = 1; }

static void dexInput(u32 down, u32 rep) {
    if (!dxBin) { if (down & KEY_B) dxLeave(); return; }
    if (dxAux) {
        dxRowsMove(rep);
        if (down & KEY_A) { dxRowAct(); return; }
        if (down & KEY_B) { if (dxSP) dxPop(); else dxAux = 0; return; }
        if (dxAux == 1 && (down & KEY_Y)) { dxMvType = dxMvType >= 17 ? -1 : dxMvType + 1; dxCur = 0; dxPgScr = 0; dxBuildAux(); return; }
        if ((dxAux == 1 || dxAux == 3) && (down & KEY_SELECT)) {
            char q[32];
            if (dxAskText(dxAux == 1 ? "Move name" : "Ability name", q, sizeof q)) {
                int best = -1, bs = 0;
                for (int k = 0; k != dxN; k++) { int m = dxNameMatch(dxr[k].l, q); if (m > bs) { bs = m; best = k; if (m == 2) break; } }
                if (best >= 0) { dxCur = best; dxCurFix(); }
            }
        }
        return;
    }
    if (!dxDetail) {
        if (down & KEY_SELECT) { dxGo(5, 0); return; }
        if (down & KEY_Y) { dxGo(6, 0); dxCur = dxFilt; dxCurFix(); return; }
        if (down & KEY_B) { dxLeave(); return; }
        if (down & KEY_X) {
            ;
            dxRebuildList();
            if (!dxIdx(dxSel) && dxLN) dxSel = dxList[0];
            dxScr = 1; dxListFix();
            int p0 = dxIdx(dxSel); dxScr = p0 > 5 ? p0 - 5 : 1; dxListFix();
        }
        if (!dxLN) return;
        int prev = dxSel, pos = dxIdx(dxSel);
        if (!pos) pos = 1;
        if (rep & KEY_DOWN) pos++;
        if (rep & KEY_UP) pos--;
        if (rep & KEY_RIGHT) pos += 10;
        if (rep & KEY_LEFT) pos -= 10;
        if (rep & KEY_R) pos += 50;
        if (rep & KEY_L) pos -= 50;
        if (pos < 1) pos = 1;
        if (pos > dxLN) pos = dxLN;
        dxSel = dxList[pos - 1];
        if (dxSel != prev) dxSlot = 0;
        if (pos < dxScr) dxScr = pos;
        if (pos >= dxScr + 11) dxScr = pos - 10;
        if (down & KEY_A) { dxDetail = 1; dxPage = 0; dxPgScr = 0; dxCur = 0; dxSecInit = 0; dxBuild(); }
        return;
    }
    if (down & KEY_SELECT) { dxGo(5, 0); return; }
    if ((down & KEY_Y) && dxSlotN[dxSel] > 0) dxSlot++;
    int pp = dxPage, rb = 0;
    if (!dxFlat) {
        if (down & KEY_R) dxPage = (dxPage + 1) % DX_NP;
        if (down & KEY_L) dxPage = (dxPage + DX_NP - 1) % DX_NP;
    }
    if ((down & KEY_X) && (dxFlat ? dxCurSec() == 7 : dxPage == 7)) { dxSortMode = !dxSortMode; if (!dxFlat) { dxPgScr = 0; dxCur = 0; } rb = 1; }
    if (dxPage != pp) { dxPgScr = 0; dxCur = 0; rb = 1; }
    if (rb) dxBuild();
    dxRowsMove(rep);
    if (down & KEY_A) { dxRowAct(); return; }
    if (down & KEY_B) {
        if (dxFromSave) { dxFromSave = 0; dxOpen = 0; homeOpen = 1; return; }
        if (dxSP) dxPop(); else { dxDetail = 0; dxListFix(); }
    }
}

/* ------------------------------------------------------------------ HOME hub and main loop (Diamond, Pearl and Platinum Companion) */
static int quitReq = 0;
#define HOME_ROWS 3
static const char *const homeName[HOME_ROWS] = { "Pokedex", "About this app", "Exit app" };
static const char *const homeSub[HOME_ROWS] = { "All 493 Pokemon: stats, moves, where to find them", "What this app is and where its data comes from", "Close the app" };
static int homeScr = 0, aboutOpen = 0;
static void homeAct(int r) {
    if (r == 0) { dxOpen = 1; homeOpen = 0; dxOpenScreen(); }
    else if (r == 1) { aboutOpen = 1; homeOpen = 0; }
    else quitReq = 1;
}
static void drawHomeTop(void) {
    C2D_TargetClear(topT, cBg);
    C2D_SceneBegin(topT); curScrW = 400;
    headerBar(25);
    T(8, 1, 0.7f, cText, "HOME");
    TC(200, 40, 0.75f, cGold, "Diamond, Pearl and Platinum");
    TC(200, 66, 0.75f, cGold, "Companion");
    TC(200, 108, 0.4f, cDim, "Pokedex  -  stats  -  moves  -  where to find every Pokemon");
    TC(200, 150, 0.36f, cDim, "Version " APP_VERSION);
}
static void drawHomeBottom(void) {
    C2D_DrawRectSolid(0, 0, Z_PANEL, 320, 24, cRed);
    TC(160, 3, 0.5f, cText, "MENU");
    for (int r = 0; r != HOME_ROWS; r++) {
        float y = (float)(32 + r * 36);
        C2D_DrawRectSolid(2, y, Z_ROW, 306, 32, r == homeRow ? cCursor : cPanel);
        TF(10, y + 1, 0.55f, 292, cText, "%s", homeName[r]);
        TF(10, y + 18, 0.34f, 292, cDim, "%s", homeSub[r]);
    }
}
static void homeInput(u32 down, u32 rep) {
    if (rep & KEY_DOWN) homeRow = (homeRow + 1) % HOME_ROWS;
    if (rep & KEY_UP)   homeRow = (homeRow + HOME_ROWS - 1) % HOME_ROWS;
    if (down & KEY_A) homeAct(homeRow);
    if (down & KEY_TOUCH) {
        touchPosition t; hidTouchRead(&t);
        if (t.py >= 32 && t.py < 32 + HOME_ROWS * 36 && ((t.py - 32) % 36) < 32) { homeRow = (t.py - 32) / 36; homeAct(homeRow); }
    }
}
static void drawAboutTop(void) {
    C2D_TargetClear(topT, cBg);
    C2D_SceneBegin(topT); curScrW = 400;
    headerBar(25);
    T(8, 1, 0.7f, cText, "ABOUT");
    TC(200, 40, 0.6f, cGold, "Diamond, Pearl and Platinum Companion");
    TC(200, 72, 0.4f, cText, "A Pokedex for the Sinnoh games.");
    TC(200, 94, 0.38f, cDim, "Base stats, types, abilities, moves, TM/HM, evolutions,");
    TC(200, 110, 0.38f, cDim, "breeding, sprites and wild locations for all 493 Pokemon.");
    TC(200, 140, 0.38f, cDim, "Data: Pokemon Platinum (pret decompilation project).");
    TC(200, 156, 0.38f, cDim, "Diamond / Pearl differences are not separated yet.");
    TC(200, 190, 0.36f, cDim, "This app never writes anything to a save.");
}
static void drawAboutBottom(void) {
    C2D_DrawRectSolid(0, 0, Z_PANEL, 320, 24, cRed);
    TC(160, 3, 0.5f, cText, "ABOUT");
    TC(160, 110, 0.4f, cDim, "Press B to go back");
}
static void unusedKeep(void) { (void)homeScr; }

int main(void) {
    gfxInitDefault();
    romfsInit();
    C3D_Init(C3D_DEFAULT_CMDBUF_SIZE);
    C2D_Init(C2D_DEFAULT_MAX_OBJECTS);
    C2D_Prepare();
    topT = C2D_CreateScreenTarget(GFX_TOP, GFX_LEFT);
    botT = C2D_CreateScreenTarget(GFX_BOTTOM, GFX_LEFT);
    tbuf = C2D_TextBufNew(8192);
    initColors();
    quitReq = 0; homeOpen = 1;
    unusedKeep();
    while (aptMainLoop()) {
        hidScanInput();
        u32 down = hidKeysDown();
        u32 rep  = repeatKeys(down, hidKeysHeld());
        if ((down & KEY_START) && !homeOpen) { dxOpen = 0; dxFromSave = 0; dxSave = 0; aboutOpen = 0; homeOpen = 1; }
        if (quitReq) break;
        if (homeOpen) homeInput(down, rep);
        else if (aboutOpen) { if (down & (KEY_B | KEY_A)) { aboutOpen = 0; homeOpen = 1; } }
        else if (dxOpen) dexInput(down, rep);
        C2D_TextBufClear(tbuf);
        C3D_FrameBegin(C3D_FRAME_SYNCDRAW);
        if (homeOpen) drawHomeTop();
        else if (aboutOpen) drawAboutTop();
        else drawDexTop();
        if (homeOpen) { C2D_TargetClear(botT, cBg); C2D_SceneBegin(botT); curScrW = 320; drawHomeBottom(); }
        else if (aboutOpen) { C2D_TargetClear(botT, cBg); C2D_SceneBegin(botT); curScrW = 320; drawAboutBottom(); }
        else { C2D_TargetClear(botT, cBg2); C2D_SceneBegin(botT); curScrW = 320; drawDexBottom(); }
        C3D_FrameEnd(0);
    }
    C2D_TextBufDelete(tbuf);
    C2D_Fini();
    C3D_Fini();
    romfsExit();
    gfxExit();
    return 0;
}
