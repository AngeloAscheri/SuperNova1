// The achievements of Super Mario Galaxy and Super Mario Galaxy 2: RetroAchievements' sets for the Wii games (game 189 by
// TheMysticalOne and suspect15, 160 achievements; game 190 by KiwiTaco, 100), each in our own words, with what it asks of the game
// (runtime/hle/galaxy.c reads it). A star is a galaxy's file name and its number there (its scenario), as the game's
// own scenario lists number them; a set of them is a mask, bit n-1 for star n.
#include <stdio.h>
#include <string.h>

#include "ach_list.h"
#include "galaxy.h"

enum Kind {
    K_STAR,        // star n of galaxy s (n2: W_*, whose file)
    K_MASK,        // every star of galaxy s in the mask n (n2: W_*)
    K_LIST,        // every star of the list s ("Galaxy:n Galaxy:n ...")
    K_ANY,         // any star of the list s
    K_STARS,       // the file has n stars (Galaxy: all of them; Galaxy 2: Power Stars, the green ones and Grandmaster's not
                   // counted) (n2: W_*)
    K_GREEN,       // Galaxy 2: n green stars
    K_ALL,         // Galaxy 2: n stars of every kind
    K_MEDALS,      // Galaxy 2: n Comet Medals
    K_WORLD,       // Galaxy 2: every Power Star of world n's galaxies (Grandmaster's not)
    K_SPEED,       // Galaxy 2: the first star of each of world n's galaxies but its last (the boss's), their best times
                   // together n2 seconds or less
    K_SCORE,       // Galaxy 2: a best score of n2 or more, the event values n (low) and n + 1 (high)
    K_FLAG,        // event flag n on
    K_VALUE,       // event value n is n2 or more
    K_PLAY16,      // the player's status: the u16 at n is n2 or more
    K_MODE,        // Mario's power-up is n now
    K_MAX_HEALTH,  // Mario's health can go up to n
    K_SPECIAL,     // a moment special() sees (n: S_*)
};
enum { W_ANY, W_MARIO, W_LUIGI };  // (Galaxy: Mario's and Luigi's stars are kept apart)
enum { S_TOAD_SHOP, S_LIBRARY };

#define A(id, title, desc, group, points, ra, kind, s, n, n2) {{id, title, desc, group, points, ra}, kind, s, n, n2}

// ================================================================== Super Mario Galaxy
enum { G1_STORY, G1_POWERS, G1_GALAXIES, G1_LUIGI };
static const char *const k_groups1[] = {"Story", "Power-ups", "Stars and galaxies", "Luigi", NULL};
#define C1(id, t, d, grp, p, ra, k, s, n, n2) A(id, t, d, G1_##grp, p, ra, k, s, n, n2)
static const Ach k_smg1[] = {
    // The story: the Grand Stars, as Mario
    C1("gateway", "Out of the Gate", "Rescue the Grand Star in Gateway Galaxy: the first star.", STORY, 5, 548009, K_STAR, "HeavensDoorGalaxy", 1, W_ANY),
    C1("terrace", "Terrace Lit", "Beat Megaleg in Bowser Jr.'s Robot Reactor and bring the Terrace its Grand Star, as Mario.", STORY, 10, 557405, K_STAR,
       "TriLegLv1Galaxy", 1, W_MARIO),
    C1("fountain", "Fountain Flowing", "Beat Bowser in Bowser's Star Reactor and bring the Fountain its Grand Star, as Mario.", STORY, 10, 558071, K_STAR,
       "KoopaBattleVs1Galaxy", 1, W_MARIO),
    C1("kitchen", "Kitchen Warm", "Beat Bowser Jr. in his Airship Armada and bring the Kitchen its Grand Star, as Mario.", STORY, 10, 557406, K_STAR,
       "KoopaJrShipLv1Galaxy", 1, W_MARIO),
    C1("bedroom", "Bedroom Bright", "Beat Bowser in his Dark Matter Plant and bring the Bedroom its Grand Star, as Mario.", STORY, 10, 558086, K_STAR,
       "KoopaBattleVs2Galaxy", 1, W_MARIO),
    C1("engine", "Engine Running", "Beat King Kaliente in Bowser Jr.'s Lava Reactor and bring the Engine Room its Grand Star, as Mario.", STORY, 10, 557407,
       K_STAR, "FloaterOtaKingGalaxy", 1, W_MARIO),
    C1("full_power", "Every Dome Aglow", "Power the whole Comet Observatory back up, as Mario: Rosalina tells of the Lumas afterward.", STORY, 10, 558087,
       K_FLAG, NULL, 172, W_MARIO),
    C1("universe", "The Center Holds", "Beat Bowser at the center of the universe, as Mario.", STORY, 25, 557408, K_STAR, "KoopaBattleVs3Galaxy", 1, W_MARIO),
    C1("toads", "Fungus Among Us", "Find the Toad Brigade in Honeyhive Galaxy, then gather 7 stars so they set up at the Comet Observatory.", STORY, 5,
       566667, K_SPECIAL, NULL, S_TOAD_SHOP, 0),
    C1("luigi_found", "Brother in the Mansion", "Save Luigi from the haunted mansion in Ghostly Galaxy.", STORY, 5, 557671, K_STAR, "PhantomGalaxy", 1, W_ANY),
    C1("red_star", "Seeing Red", "Find the red star in Gateway Galaxy.", STORY, 5, 558162, K_STAR, "HeavensDoorGalaxy", 2, W_ANY),
    C1("library", "Story Corner", "Open Rosalina's library.", STORY, 5, 558070, K_SPECIAL, NULL, S_LIBRARY, 0),
    C1("storybook", "The Last Page", "Hear every chapter of Rosalina's storybook.", STORY, 10, 562827, K_VALUE, NULL, 11, 10),
    C1("grand_finale", "One for the Road", "Take the star in Grand Finale Galaxy.", STORY, 10, 562700, K_STAR, "PeachCastleFinalGalaxy", 1, W_ANY),
    // Power-ups
    C1("life_mushroom", "Six Pieces of Health", "Eat a Life Mushroom.", POWERS, 2, 559307, K_MAX_HEALTH, NULL, 6, 0),
    C1("rainbow", "Every Color at Once", "Become Rainbow Mario.", POWERS, 2, 557666, K_MODE, NULL, 1, 0),
    C1("bee", "Busy Bee", "Become Bee Mario.", POWERS, 2, 557945, K_MODE, NULL, 4, 0),
    C1("ice", "Cold Feet", "Become Ice Mario.", POWERS, 2, 557667, K_MODE, NULL, 3, 0),
    C1("boo", "See-Through", "Become Boo Mario.", POWERS, 2, 557668, K_MODE, NULL, 6, 0),
    C1("fire", "Hot Hands", "Become Fire Mario.", POWERS, 2, 557946, K_MODE, NULL, 2, 0),
    C1("spring", "Boing", "Become Spring Mario.", POWERS, 2, 557947, K_MODE, NULL, 5, 0),
    // Stars and galaxies
    C1("comet_speedy", "Beat the Clock", "Take a Speedy Comet's star.", GALAXIES, 3, 562828, K_ANY, "EggStarGalaxy:4 CannonFleetGalaxy:4 SandClockGalaxy:4 StarDustGalaxy:4",
       0, 0),
    C1("comet_daredevil", "One Hit", "Take a Daredevil Comet's star.", GALAXIES, 3, 558165, K_ANY,
       "BattleShipGalaxy:4 CosmosGardenGalaxy:4 HellProminenceGalaxy:4 OceanPhantomCaveGalaxy:4 PhantomGalaxy:4", 0, 0),
    C1("comet_cosmic", "Outrun Yourself", "Take a Cosmic Comet's star: win a race against Cosmic Mario.", GALAXIES, 3, 562829, K_ANY,
       "HoneyBeeKingdomGalaxy:4 IceVolcanoGalaxy:4 OceanRingGalaxy:4 ReverseKingdomGalaxy:4", 0, 0),
    C1("comet_fast_foe", "Quick Enemies", "Take a Fast Foe Comet's star.", GALAXIES, 3, 558166, K_ANY, "FactoryGalaxy:4 HeavenlyBeachGalaxy:4", 0, 0),
    C1("comet_purple", "Purple Haul", "Take a Purple Comet's star.", GALAXIES, 5, 562830, K_ANY,
       "BattleShipGalaxy:5 CannonFleetGalaxy:5 CosmosGardenGalaxy:5 EggStarGalaxy:5 FactoryGalaxy:5 HeavenlyBeachGalaxy:5 HellProminenceGalaxy:5 "
       "HoneyBeeKingdomGalaxy:5 IceVolcanoGalaxy:5 OceanPhantomCaveGalaxy:5 OceanRingGalaxy:5 PhantomGalaxy:5 ReverseKingdomGalaxy:5 SandClockGalaxy:5 "
       "StarDustGalaxy:5",
       0, 0),
    C1("green_stars", "Green Light", "Find all three green stars.", GALAXIES, 5, 558512, K_LIST, "BattleShipGalaxy:7 OceanFloaterLandGalaxy:2 SandClockGalaxy:7", 0,
       0),
    C1("trials", "Trial Run", "Clear all three trial galaxies: Rolling Gizmo, Loopdeeswoop and Bubble Blast.", GALAXIES, 5, 562831, K_LIST,
       "TamakoroExLv2Galaxy:1 SurfingLv2Galaxy:1 CubeBubbleExLv2Galaxy:1", 0, 0),
    C1("hungry_lumas", "Feeding Time", "Take the star of each of the seven galaxies a Hungry Luma opens.", GALAXIES, 10, 558167, K_LIST,
       "BeltConveyerExGalaxy:1 CocoonExGalaxy:1 TearDropGalaxy:1 FishTunnelGalaxy:1 TransformationExGalaxy:1 TeresaMario2DGalaxy:1 SnowCapsuleGalaxy:1", 0, 0),
    C1("good_egg", "Good Egg, All Done", "Take every star in Good Egg Galaxy but its Purple Comet's.", GALAXIES, 5, 562832, K_MASK, "EggStarGalaxy", 0x2f, W_ANY),
    C1("honeyhive", "Hive Mind", "Take every star in Honeyhive Galaxy but its Purple Comet's.", GALAXIES, 5, 558514, K_MASK, "HoneyBeeKingdomGalaxy", 0x2f, W_ANY),
    C1("space_junk", "Spring Cleaning", "Take every star in Space Junk Galaxy but its Purple Comet's.", GALAXIES, 5, 562833, K_MASK, "StarDustGalaxy", 0x2f, W_ANY),
    C1("battlerock", "Rock Solid", "Take every star in Battlerock Galaxy but its Purple Comet's.", GALAXIES, 5, 558515, K_MASK, "BattleShipGalaxy", 0x6f, W_ANY),
    C1("beach_bowl", "Day at the Beach", "Take every star in Beach Bowl Galaxy but its Purple Comet's.", GALAXIES, 5, 562834, K_MASK, "HeavenlyBeachGalaxy", 0x2f,
       W_ANY),
    C1("ghostly", "House Cleared", "Take every star in Ghostly Galaxy but its Purple Comet's.", GALAXIES, 5, 558516, K_MASK, "PhantomGalaxy", 0x2f, W_ANY),
    C1("gusty_garden", "Gone with the Wind", "Take every star in Gusty Garden Galaxy but its Purple Comet's.", GALAXIES, 5, 562835, K_MASK, "CosmosGardenGalaxy",
       0x2f, W_ANY),
    C1("freezeflame", "Hot and Cold", "Take every star in Freezeflame Galaxy but its Purple Comet's.", GALAXIES, 5, 558517, K_MASK, "IceVolcanoGalaxy", 0x2f,
       W_ANY),
    C1("dusty_dune", "Sand in Every Shoe", "Take every star in Dusty Dune Galaxy but its Purple Comet's.", GALAXIES, 5, 562836, K_MASK, "SandClockGalaxy", 0x6f,
       W_ANY),
    C1("gold_leaf", "Autumn Harvest", "Take every star in Gold Leaf Galaxy but its Purple Comet's.", GALAXIES, 5, 558518, K_MASK, "ReverseKingdomGalaxy", 0x2f,
       W_ANY),
    C1("sea_slide", "Making Waves", "Take every star in Sea Slide Galaxy but its Purple Comet's.", GALAXIES, 5, 562837, K_MASK, "OceanRingGalaxy", 0x2f, W_ANY),
    C1("toy_time", "Toy Box Emptied", "Take every star in Toy Time Galaxy but its Purple Comet's.", GALAXIES, 5, 558519, K_MASK, "FactoryGalaxy", 0x2f, W_ANY),
    C1("deep_dark", "Out of the Depths", "Take every star in Deep Dark Galaxy but its Purple Comet's.", GALAXIES, 5, 562838, K_MASK, "OceanPhantomCaveGalaxy",
       0x2f, W_ANY),
    C1("dreadnought", "Fleet Sunk", "Take every star in Dreadnought Galaxy but its Purple Comet's.", GALAXIES, 5, 558520, K_MASK, "CannonFleetGalaxy", 0x2f,
       W_ANY),
    C1("melty_molten", "Cooled Off", "Take every star in Melty Molten Galaxy but its Purple Comet's.", GALAXIES, 5, 562839, K_MASK, "HellProminenceGalaxy", 0x2f,
       W_ANY),
    // Luigi: his own file once Mario has every star
    C1("luigi_unlocked", "Player Two Has Entered", "Take all 120 stars as Mario and beat Bowser again: Luigi can be played.", LUIGI, 10, 562720, K_FLAG, NULL,
       176, W_MARIO),
    C1("terrace_luigi", "Terrace Lit Again", "Beat Megaleg and bring the Terrace its Grand Star, as Luigi.", LUIGI, 10, 558139, K_STAR, "TriLegLv1Galaxy", 1, W_LUIGI),
    C1("fountain_luigi", "Fountain Flowing Again", "Beat Bowser and bring the Fountain its Grand Star, as Luigi.", LUIGI, 10, 557409, K_STAR,
       "KoopaBattleVs1Galaxy", 1, W_LUIGI),
    C1("kitchen_luigi", "Kitchen Warm Again", "Beat Bowser Jr. and bring the Kitchen its Grand Star, as Luigi.", LUIGI, 10, 558141, K_STAR,
       "KoopaJrShipLv1Galaxy", 1, W_LUIGI),
    C1("bedroom_luigi", "Bedroom Bright Again", "Beat Bowser and bring the Bedroom its Grand Star, as Luigi.", LUIGI, 10, 557410, K_STAR, "KoopaBattleVs2Galaxy",
       1, W_LUIGI),
    C1("engine_luigi", "Engine Running Again", "Beat King Kaliente and bring the Engine Room its Grand Star, as Luigi.", LUIGI, 10, 558142, K_STAR,
       "FloaterOtaKingGalaxy", 1, W_LUIGI),
    C1("full_power_luigi", "Every Dome Aglow Again", "Power the whole Comet Observatory back up, as Luigi.", LUIGI, 10, 557411, K_FLAG, NULL, 172, W_LUIGI),
    C1("universe_luigi", "Green Hero", "Beat Bowser at the center of the universe, as Luigi.", LUIGI, 10, 558143, K_STAR, "KoopaBattleVs3Galaxy", 1, W_LUIGI),
    C1("luigi_120", "Sky Full of Stars", "Take 120 stars as Luigi.", LUIGI, 10, 557944, K_STARS, NULL, 120, W_LUIGI),
};

// ================================================================== Super Mario Galaxy 2
enum { G2_STORY, G2_STARS, G2_WORLDS, G2_SPEED, G2_MORE };
static const char *const k_groups2[] = {"Story", "Stars and medals", "Worlds", "Speedruns", "On the Starship", NULL};
#define C2(id, t, d, grp, p, ra, k, s, n, n2) A(id, t, d, G2_##grp, p, ra, k, s, n, n2)
static const Ach k_smg2[] = {
    C2("star_1", "First Light", "Collect a Power Star.", STORY, 1, 560828, K_STARS, NULL, 1, 0),
    C2("star_16", "Gate Opener", "Collect 16 Power Stars.", STORY, 3, 560829, K_STARS, NULL, 16, 0),
    C2("star_40", "Halfway There", "Collect 40 Power Stars.", STORY, 5, 560830, K_STARS, NULL, 40, 0),
    C2("star_70", "Closing In", "Collect 70 Power Stars.", STORY, 10, 560831, K_STARS, NULL, 70, 0),
    C2("grand_1", "Flotilla Sunk", "Beat Gobblegut in Bowser Jr.'s Fiery Flotilla: the first Grand Star.", STORY, 10, 560833, K_STAR, "VsKoopaJrLv1Galaxy", 1, 0),
    C2("grand_2", "Lava Lair Cooled", "Beat Bowser in his Lava Lair: the second Grand Star.", STORY, 10, 560834, K_STAR, "VsKoopaLv1Galaxy", 1, 0),
    C2("grand_3", "Hammer Down", "Beat the Megahammer in Bowser Jr.'s Fearsome Fleet: the third Grand Star.", STORY, 10, 560835, K_STAR, "KoopaJrLv2Galaxy", 1, 0),
    C2("grand_4", "Through the Gauntlet", "Beat Bowser in his Gravity Gauntlet: the fourth Grand Star.", STORY, 10, 560836, K_STAR, "VsKoopaGravityGalaxy", 1, 0),
    C2("grand_5", "Boom Bunker Busted", "Beat the Boomsday Machine in Bowser Jr.'s Boom Bunker: the fifth Grand Star.", STORY, 10, 560837, K_STAR,
       "VsKoopaJrLv3Galaxy", 1, 0),
    C2("grand_6", "Peach Saved Again", "Beat Bowser in his Galaxy Generator: the last Grand Star.", STORY, 25, 560838, K_STAR, "VsKoopaLv3Galaxy", 1, 0),
    C2("star_120", "Full Power", "Collect all 120 Power Stars.", STARS, 25, 560832, K_STARS, NULL, 120, 0),
    C2("medal_16", "Medal Collector", "Collect 16 Comet Medals.", STARS, 10, 561199, K_MEDALS, NULL, 16, 0),
    C2("medal_32", "Medal Hoarder", "Collect 32 Comet Medals.", STARS, 10, 561200, K_MEDALS, NULL, 32, 0),
    C2("medal_48", "Every Medal Bar One", "Collect 48 Comet Medals.", STARS, 10, 561201, K_MEDALS, NULL, 48, 0),
    C2("green_20", "Going Green", "Collect 20 green stars.", STARS, 10, 561253, K_GREEN, NULL, 20, 0),
    C2("green_40", "Greener", "Collect 40 green stars.", STARS, 10, 561254, K_GREEN, NULL, 40, 0),
    C2("green_60", "Half the Green", "Collect 60 green stars.", STARS, 10, 561255, K_GREEN, NULL, 60, 0),
    C2("green_80", "Green Streak", "Collect 80 green stars.", STARS, 10, 561256, K_GREEN, NULL, 80, 0),
    C2("green_100", "Green Thumb", "Collect 100 green stars.", STARS, 10, 561257, K_GREEN, NULL, 100, 0),
    C2("green_120", "Every Green Star", "Collect all 120 green stars: Grandmaster Galaxy opens.", STARS, 25, 561258, K_GREEN, NULL, 120, 0),
    C2("grandmaster_1", "The Ultimate Medal", "Clear The Ultimate Test in Grandmaster Galaxy with its Comet Medal.", STARS, 10, 561261, K_SPECIAL, NULL, 2, 0),
    C2("grandmaster_2", "Every Star There Is", "Clear The Perfect Run in Grandmaster Galaxy: all 242 stars.", STARS, 25, 561262, K_ALL, NULL, 242, 0),
    C2("coins_9999", "Coin Ghost", "Save up 9,999 coins: a green ghost of Luigi waits in every star.", STARS, 25, 561654, K_PLAY16, NULL, 0x14, 9999),
    C2("world_1", "World 1 Done", "Collect every Power Star of World 1.", WORLDS, 10, 561242, K_WORLD, NULL, 1, 0),
    C2("world_2", "World 2 Done", "Collect every Power Star of World 2.", WORLDS, 10, 561243, K_WORLD, NULL, 2, 0),
    C2("world_3", "World 3 Done", "Collect every Power Star of World 3.", WORLDS, 10, 561244, K_WORLD, NULL, 3, 0),
    C2("world_4", "World 4 Done", "Collect every Power Star of World 4.", WORLDS, 10, 561245, K_WORLD, NULL, 4, 0),
    C2("world_5", "World 5 Done", "Collect every Power Star of World 5.", WORLDS, 10, 561246, K_WORLD, NULL, 5, 0),
    C2("world_6", "World 6 Done", "Collect every Power Star of World 6.", WORLDS, 10, 561247, K_WORLD, NULL, 6, 0),
    C2("world_s", "World S Done", "Collect every Power Star of World S, Grandmaster Galaxy aside.", WORLDS, 10, 561248, K_WORLD, NULL, 7, 0),
    C2("speed_1", "World 1 in a Hurry", "Clear the first star of each World 1 galaxy, the Fiery Flotilla aside, in 12 minutes of best times together.", SPEED,
       25, 561987, K_SPEED, NULL, 1, 12 * 60),
    C2("speed_2", "World 2 in a Hurry", "Clear the first star of each World 2 galaxy, the Lava Lair aside, in 12 minutes of best times together.", SPEED, 25,
       561988, K_SPEED, NULL, 2, 12 * 60),
    C2("speed_3", "World 3 in a Hurry", "Clear the first star of each World 3 galaxy, the Fearsome Fleet aside, in 10 minutes of best times together.", SPEED,
       25, 561989, K_SPEED, NULL, 3, 10 * 60),
    C2("speed_4", "World 4 in a Hurry", "Clear the first star of each World 4 galaxy, the Gravity Gauntlet aside, in 13 minutes of best times together.", SPEED,
       25, 561990, K_SPEED, NULL, 4, 13 * 60),
    C2("speed_5", "World 5 in a Hurry", "Clear the first star of each World 5 galaxy, the Boom Bunker aside, in 13 minutes of best times together.", SPEED,
       25, 561991, K_SPEED, NULL, 5, 13 * 60),
    C2("speed_6", "World 6 in a Hurry", "Clear the first star of each World 6 galaxy, the Galaxy Generator aside, in 14 minutes of best times together.", SPEED,
       25, 561992, K_SPEED, NULL, 6, 14 * 60),
    C2("speed_s", "World S in a Hurry", "Clear the first star of each World S galaxy, Grandmaster aside, in 11 minutes of best times together.", SPEED, 25,
       561993, K_SPEED, NULL, 7, 11 * 60),
    C2("chimp_stomp", "Stomp Champ", "Score 15,000 or more in the Chimp's Stomp Challenge in Fluffy Bluff Galaxy.", MORE, 10, 562041, K_SCORE, NULL, 4,
       15000),
    C2("chimp_score", "High Scorer", "Score 13,000 or more in the Chimp's Score Challenge in Honeyhop Galaxy.", MORE, 10, 562741, K_SCORE, NULL, 6, 13000),
    C2("chimp_coin", "Coin Diver", "Score 15,000 or more in the Chimp's Coin Challenge in Slimy Spring Galaxy.", MORE, 10, 562760, K_SCORE, NULL, 8, 15000),
    C2("chimp_skate", "Figure Eights", "Score 750 or more in the Chimp's Skating Challenge in Freezy Flake Galaxy.", MORE, 10, 562066, K_SCORE, NULL, 14, 750),
};

// Galaxy 2's galaxies: which world, its green stars (its others are Power Stars), its Comet Medal's place in the order
static const struct { const char *name; int world, green; } k_g2[] = {
    {"IslandFleetGalaxy", 1, 0x38}, {"YosshiHomeGalaxy", 1, 0x38}, {"DigMineGalaxy", 1, 0x38}, {"MokumokuValleyGalaxy", 1, 0x38},
    {"RedBlueExGalaxy", 1, 0xc}, {"AbekobeGalaxy", 1, 0xc}, {"VsKoopaJrLv1Galaxy", 1, 0xc},
    {"HomeCenterGalaxy", 2, 0x38}, {"BigWaterFallGalaxy", 2, 0x38}, {"GoroRockGalaxy", 2, 0x38}, {"StarCreekGalaxy", 2, 0x38},
    {"JungleGliderGalaxy", 2, 0xc}, {"FlowerHighlandGalaxy", 2, 0xc}, {"VsKoopaLv1Galaxy", 2, 0xc},
    {"BigTree2Galaxy", 3, 0x38}, {"CloudGardenGalaxy", 3, 0x38}, {"GhostConveyorGalaxy", 3, 0x38}, {"WhiteSnowGalaxy", 3, 0x38},
    {"TamakoroPlanetGalaxy", 3, 0xc}, {"TimerSwitchingPlatformGalaxy", 3, 0xc}, {"KoopaJrLv2Galaxy", 3, 0xc},
    {"BigGalaxy", 4, 0x38}, {"OmoteuLandGalaxy", 4, 0x38}, {"TropicalResortGalaxy", 4, 0x38}, {"WanwanFactoryGalaxy", 4, 0x38},
    {"MysteryCandyGalaxy", 4, 0xc}, {"HoneyBeeVillageGalaxy", 4, 0xc}, {"VsKoopaGravityGalaxy", 4, 0xc},
    {"ThunderFleetGalaxy", 5, 0x38}, {"QuicksandGalaxy", 5, 0x38}, {"KachikochiLavaGalaxy", 5, 0x38}, {"TeresaLabyrinthGalaxy", 5, 0x38},
    {"ChaosGravityGalaxy", 5, 0xc}, {"ChallengeGliderGalaxy", 5, 0xc}, {"VsKoopaJrLv3Galaxy", 5, 0xc},
    {"TwisterTowerGalaxy", 6, 0x38}, {"AncientExcavationGalaxy", 6, 0x38}, {"LongForCastleGalaxy", 6, 0x38}, {"MagicGalaxy", 6, 0x38},
    {"MemoryRoadGalaxy", 6, 0xc}, {"UnderGroundDangeonGalaxy", 6, 0xc}, {"VsKoopaLv3Galaxy", 6, 0xc},
    {"MarioOnMarioGalaxy", 7, 0xc}, {"TamakoroSliderGalaxy", 7, 0xc}, {"SecretAthleticGalaxy", 7, 0xc}, {"MadnessOnimasuGalaxy", 7, 0xc},
    {"KingOfKingsGalaxy", 7, 0xc}, {"SwitchMoveBlockGalaxy", 7, 0xc}, {"DimensionBigCastleGalaxy", 7, 0},
};
#define N_G2 ((int)(sizeof k_g2 / sizeof *k_g2))
#define GRANDMASTER (N_G2 - 1)
static int all_of(int i) { return k_g2[i].green == 0x38 ? 0x3f : k_g2[i].green == 0xc ? 0xf : 0x3; }  // (its stars: 6, 4 or Grandmaster's 2)
static int popcount(int m) { int n = 0; for (; m; m &= m - 1) n++; return n; }

// ================================================================== the lists
const Ach *ach_list(int g, int *n) {
    *n = g ? (int)(sizeof k_smg2 / sizeof *k_smg2) : (int)(sizeof k_smg1 / sizeof *k_smg1);
    return g ? k_smg2 : k_smg1;
}
const char *ach_list_group(int g, int group) {
    const char *const *l = g ? k_groups2 : k_groups1;
    for (int i = 0; i <= group; i++) if (!l[i]) return NULL;
    return l[group];
}

static bool whose(int who) { return who == W_ANY || (who == W_LUIGI) == gx_luigi_file(); }
// "Galaxy:n Galaxy:n": how many of them the file has, of how many
static int list_have(const char *s, int *total) {
    int have = 0, n = 0;
    char name[48];
    int star, used;
    for (const char *p = s; p && sscanf(p, " %47[^:]:%d%n", name, &star, &used) == 2; p += used) {
        n++;
        if (gx_stars(name) >> (star - 1) & 1) have++;
    }
    *total = n;
    return have;
}
static int g1_total(void) {  // (every galaxy's record: the stars of the file)
    static const char *const all[] = {"HeavensDoorGalaxy", "EggStarGalaxy", "HoneyBeeKingdomGalaxy", "SurfingLv1Galaxy", "FlipPanelExGalaxy",
        "BeltConveyerExGalaxy", "TriLegLv1Galaxy", "StarDustGalaxy", "TamakoroExLv1Galaxy", "BattleShipGalaxy", "BreakDownPlanetGalaxy", "CocoonExGalaxy",
        "KoopaBattleVs1Galaxy", "HeavenlyBeachGalaxy", "CubeBubbleExLv1Galaxy", "PhantomGalaxy", "OceanFloaterLandGalaxy", "TearDropGalaxy",
        "TeresaMario2DGalaxy", "KoopaJrShipLv1Galaxy", "CosmosGardenGalaxy", "IceVolcanoGalaxy", "HoneyBeeExGalaxy", "SandClockGalaxy", "SnowCapsuleGalaxy",
        "KoopaBattleVs2Galaxy", "ReverseKingdomGalaxy", "OceanRingGalaxy", "SkullSharkGalaxy", "FactoryGalaxy", "TransformationExGalaxy",
        "FloaterOtaKingGalaxy", "OceanPhantomCaveGalaxy", "CannonFleetGalaxy", "DarkRoomGalaxy", "HellProminenceGalaxy", "FishTunnelGalaxy",
        "KoopaBattleVs3Galaxy", "TamakoroExLv2Galaxy", "SurfingLv2Galaxy", "CubeBubbleExLv2Galaxy"};  // (Grand Finale's isn't one of the 120)
    int n = 0;
    for (size_t i = 0; i < sizeof all / sizeof *all; i++) n += popcount(gx_stars(all[i]));
    return n;
}
// Galaxy 2: the Power Stars (green and Grandmaster's aside), the green ones, every one
static void g2_counts(int *power, int *green, int *all, int *medals) {
    *power = *green = *all = *medals = 0;
    for (int i = 0; i < N_G2; i++) {
        int m = gx_stars(k_g2[i].name);
        *all += popcount(m);
        *green += popcount(m & k_g2[i].green);
        if (i != GRANDMASTER) *power += popcount(m & ~k_g2[i].green);
        if (i != GRANDMASTER && gx_galaxy_flags(k_g2[i].name) & 1) ++*medals;
    }
}

bool ach_list_met(int g, const Ach *a, int *have, int *need) {
    *have = *need = 0;
    int p, gr, al, md, t;
    switch (a->kind) {
    case K_STAR: return whose(a->n2) && (gx_stars(a->s) >> (a->n - 1) & 1);
    case K_MASK:
        *need = popcount(a->n), *have = popcount(gx_stars(a->s) & a->n);
        return whose(a->n2) && *have == *need;
    case K_LIST: *have = list_have(a->s, need); return *have == *need;
    case K_ANY: return list_have(a->s, &t) > 0;
    case K_STARS:
        if (g == 0) {
            *have = g1_total(), *need = a->n;
            return whose(a->n2) && *have >= *need;
        }
        g2_counts(&p, &gr, &al, &md);
        *have = p, *need = a->n;
        return p >= a->n;
    case K_GREEN: g2_counts(&p, &gr, &al, &md); *have = gr, *need = a->n; return gr >= a->n;
    case K_ALL: g2_counts(&p, &gr, &al, &md); *have = al, *need = a->n; return al >= a->n;
    case K_MEDALS: g2_counts(&p, &gr, &al, &md); *have = md, *need = a->n; return md >= a->n;
    case K_WORLD:
        for (int i = 0; i < N_G2; i++) {
            if (k_g2[i].world != a->n || i == GRANDMASTER) continue;
            int m = gx_stars(k_g2[i].name), want = all_of(i) & ~k_g2[i].green;
            *need += popcount(want), *have += popcount(m & want);
        }
        return *need && *have == *need;
    case K_SPEED: {
        int last = -1;
        for (int i = 0; i < N_G2; i++) if (k_g2[i].world == a->n) last = i;
        uint32_t frames = 0;
        bool all_done = true;
        for (int i = 0; i < N_G2; i++) {
            if (k_g2[i].world != a->n || i == last) continue;
            uint32_t b = gx_best_time(k_g2[i].name, 1);
            if (!(gx_stars(k_g2[i].name) & 1) || !b) all_done = false;
            frames += b;
        }
        *have = all_done ? (int)(frames / 60) : 0, *need = 0;  // (not a count shown: a time)
        return all_done && frames <= (uint32_t)a->n2 * 60;
    }
    case K_SCORE: return gx_value(a->n) + (gx_value(a->n + 1) << 16) >= a->n2;
    case K_FLAG: return whose(a->n2) && gx_flag(a->n);
    case K_VALUE: return gx_value(a->n) >= a->n2;
    case K_PLAY16: return gx_play_u16((unsigned)a->n) >= a->n2;
    case K_MODE: return gx_mode() == a->n;
    case K_MAX_HEALTH: return gx_max_health() >= a->n;
    case K_SPECIAL:
        if (g == 0 && a->n == S_TOAD_SHOP) return (gx_stars("HoneyBeeKingdomGalaxy") & 1) && g1_total() >= 7;
        if (g == 0 && a->n == S_LIBRARY) return gx_value(10) == 0 && (gx_stars("KoopaBattleVs1Galaxy") & 1);
        if (g == 1 && a->n == 2) return (gx_stars("DimensionBigCastleGalaxy") & 1) && (gx_galaxy_flags("DimensionBigCastleGalaxy") & 1);
        return false;
    default: return false;
    }
}
