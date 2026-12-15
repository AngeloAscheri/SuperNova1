// The achievements of Super Mario Galaxy and Super Mario Galaxy 2: RetroAchievements' sets for the Wii games (game 189 by
// TheMysticalOne and suspect15, 160 achievements; game 190 by KiwiTaco, 100), each in our own words, with what it asks of the game
// (runtime/hle/galaxy.c reads it). A star is a galaxy's file name and its number there (its scenario), as the game's
// own scenario lists number them; a set of them is a mask, bit n-1 for star n.
#include <stdio.h>
#include <string.h>

#include "../hle.h"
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
    K_RACE,        // Galaxy: a race's best time (the event values n, high, and n + 1, low: frames) under n2 frames
    K_BEST,        // Galaxy 2: star n of galaxy s has a best time under n2 frames
    K_RUN,         // a star of galaxy s (n; 0: any) collected in a run that meets rule n2 (ach_on_clear)
    K_LIVE,        // in a run (in galaxy s; NULL: any) a count reaches n2 (n: L_*)
    K_BANK,        // Galaxy 2: Banktoad keeps n Star Bits
    K_RA,          // the set's own conditions, as RetroAchievements writes them (runtime/hle/ach_ra.c)
};
enum { L_COINS, L_BITS, L_BONUS_PAIR };
// What a star's run has to be (K_RUN)
typedef struct {
    float max_s;                // under this many seconds (0: any)
    int max_jumps, max_spins;   // (-1: any)
    int min_bits, min_coins, min_purple;  // as the star is taken
    bool no_death, no_hits;
    uint32_t never;             // power-ups not had (a bit per PlayerMode)
    int mode_now;               // the power-up he has as he takes it (-1: any)
    int health_now;             // (0: any)
    int mode_max, mode_max_n;   // that power-up taken on no more than n times (-1: none)
    int who;                    // W_*
} RunRule;
enum { W_ANY, W_MARIO, W_LUIGI };  // (Galaxy: Mario's and Luigi's stars are kept apart)
enum { S_TOAD_SHOP, S_LIBRARY };

#define A(id, title, desc, group, points, ra, kind, s, n, n2) {{id, title, desc, group, points, ra}, kind, s, n, n2}

// ================================================================== Super Mario Galaxy
enum { G1_STORY, G1_POWERS, G1_GALAXIES, G1_LUIGI, G1_CHALLENGES };
static const char *const k_groups1[] = {"Story", "Power-ups", "Stars and galaxies", "Luigi", "Challenges", NULL};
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
    C1("surf_101", "Hang Ten", "Ride the course in Surfing 101 (Loopdeeloop Galaxy) in under a minute.", CHALLENGES, 10, 574560, K_RACE, NULL, 6, 3600),
    C1("surf_wave", "Big Wave Rider", "Ride The Galaxy's Greatest Wave (Loopdeeswoop Galaxy) in under a minute.", CHALLENGES, 10, 580878, K_RACE, NULL, 8, 3600),
    C1("boo_race", "Ghost Outrun", "Win A Very Spooky Sprint in Ghostly Galaxy in under a minute.", CHALLENGES, 10, 574892, K_RACE, NULL, 2, 3600),
    C1("boo_race_2", "Bone Dry Dash", "Win Racing the Spooky Speedster in Boo's Boneyard Galaxy in under 45 seconds.", CHALLENGES, 10, 578550, K_RACE, NULL, 4, 2700),
    C1("penguin_race", "Flipper Speed", "Win Faster than a Speeding Penguin in Sea Slide Galaxy in under 1:15.", CHALLENGES, 10, 577317, K_RACE, NULL, 0, 4500),
    C1("dino_speed", "Extinct in Record Time", "Take the Dino Piranha Speed Run star in Good Egg Galaxy in under 2 minutes.", CHALLENGES, 5, 576048, K_RUN, "EggStarGalaxy", 4, 0),
    C1("omelet", "Fast Food", "Take the Purple Coin Omelet star in Good Egg Galaxy in under 1:30.", CHALLENGES, 10, 574407, K_RUN, "EggStarGalaxy", 5, 1),
    C1("pull_star_speed", "Pulled Along", "Take the Pull Star Path Speed Run star in Space Junk Galaxy in under 2:20.", CHALLENGES, 10, 568924, K_RUN, "StarDustGalaxy", 4, 2),
    C1("spacewalk", "Quick Spacewalk", "Take the Purple Coin Spacewalk star in Space Junk Galaxy in under a minute.", CHALLENGES, 10, 578124, K_RUN, "StarDustGalaxy", 5, 3),
    C1("sticky", "Unstuck", "Take the star of A Very Sticky Situation in Sling Pod Galaxy in under 50 seconds.", CHALLENGES, 10, 580654, K_RUN, "CocoonExGalaxy", 1, 4),
    C1("swim_test", "Passed with Honors", "Take the star of Passing the Swim Test in Beach Bowl Galaxy in under a minute.", CHALLENGES, 10, 578993, K_RUN, "HeavenlyBeachGalaxy", 2, 5),
    C1("mansion_fast", "Mansion Dash", "Take the Matter Splatter Mansion star in Ghostly Galaxy in under a minute.", CHALLENGES, 10, 579086, K_RUN, "PhantomGalaxy", 6, 6),
    C1("sandblast", "Sand Sprinter", "Take the Sandblast Speed Run star in Dusty Dune Galaxy in under 3 minutes.", CHALLENGES, 10, 575756, K_RUN, "SandClockGalaxy", 4, 7),
    C1("woods_purple", "Through the Woods", "Take the Purple Coins in the Woods star in Gold Leaf Galaxy in under 2:30.", CHALLENGES, 10, 580454, K_RUN, "ReverseKingdomGalaxy", 5, 8),
    C1("topman_speed", "Topped Off", "Take the Topman Tribe Speed Run star in Dreadnought Galaxy in under 2:30.", CHALLENGES, 10, 580455, K_RUN, "CannonFleetGalaxy", 4, 9),
    C1("luigi_purple_fast", "Toy Box Sprint", "Take the Luigi's Purple Coins star in Toy Time Galaxy in under 2 minutes.", CHALLENGES, 10, 579914, K_RUN, "FactoryGalaxy", 5, 10),
    C1("clouds_fast", "Hole in One", "Take the star of Rolling in the Clouds in Rolling Green Galaxy in under 40 seconds.", CHALLENGES, 10, 574734, K_RUN, "TamakoroExLv1Galaxy", 1, 11),
    C1("clouds_bits", "Rolling in Riches", "Take the star of Rolling in the Clouds in Rolling Green Galaxy with 125 or more Star Bits and no life lost.", CHALLENGES, 5, 580849, K_RUN, "TamakoroExLv1Galaxy", 1, 12),
    C1("mansion_bits", "Bits of the Mansion", "Take the Matter Splatter Mansion star in Ghostly Galaxy with 80 or more Star Bits.", CHALLENGES, 10, 574979, K_RUN, "PhantomGalaxy", 6, 13),
    C1("sticky_wall_bits", "Sweet Haul", "Take the star of Scaling the Sticky Wall in Honeyclimb Galaxy with 250 or more Star Bits and no life lost.", CHALLENGES, 10, 577038, K_RUN, "HoneyBeeExGalaxy", 1, 14),
    C1("gizmo_coins", "Geared for Coins", "Take the star of Gizmos, Gears, and Gadgets in Rolling Gizmo Galaxy with 100 or more coins.", CHALLENGES, 10, 582642, K_RUN, "TamakoroExLv2Galaxy", 1, 15),
    C1("cube_purple", "Cube Collector", "Take the Purple Coins on the Puzzle Cube star in Gusty Garden Galaxy with 125 or more purple coins.", CHALLENGES, 10, 580453, K_RUN, "CosmosGardenGalaxy", 5, 16),
    C1("luigi_purple_all", "Every Purple Coin", "Take the Luigi's Purple Coins star in Toy Time Galaxy with all 150 purple coins.", CHALLENGES, 50, 571326, K_RUN, "FactoryGalaxy", 5, 17),
    C1("snack_bee", "Taste Tester", "Take the star of Choosing a Favorite Snack in Sand Spiral Galaxy as Bee Mario.", CHALLENGES, 5, 580456, K_RUN, "TransformationExGalaxy", 1, 18),
    C1("mecha_no_spring", "No Springs Attached", "Beat Heavy Metal Mecha-Bowser in Toy Time Galaxy as Mario without a Spring Mushroom and with no life lost.", CHALLENGES, 10, 579838, K_RUN, "FactoryGalaxy", 1, 19),
    C1("cake_lane_luigi", "Born to Bounce", "Take the star of Bouncing Down Cake Lane in Toy Time Galaxy as Luigi without a Spring Mushroom.", CHALLENGES, 10, 577320, K_RUN, "FactoryGalaxy", 3, 20),
    C1("brrr_ice", "Thin Ice", "Take the star of The Frozen Peak of Baron Brrr in Freezeflame Galaxy becoming Ice Mario no more than twice, with no life lost.", CHALLENGES, 10, 575745, K_RUN, "IceVolcanoGalaxy", 1, 21),
    C1("core_fire", "Low Heat", "Take the star of Freezeflame's Blistering Core in Freezeflame Galaxy becoming Fire Mario no more than twice.", CHALLENGES, 5, 582641, K_RUN, "IceVolcanoGalaxy", 2, 22),
    C1("rain_bee", "Rain or Shine", "Take the star of When It Rains, It Pours in Gold Leaf Galaxy as Bee Mario, never losing the bee suit.", CHALLENGES, 5, 580588, K_RUN, "ReverseKingdomGalaxy", 3, 23),
    C1("bugaboom_bee", "Stinger Kept", "Beat Big Bad Bugaboom in Honeyhive Galaxy as Bee Mario, never losing the bee suit.", CHALLENGES, 5, 577066, K_RUN, "HoneyBeeKingdomGalaxy", 3, 24),
    C1("satellite_ground", "Feet on the Ground", "Take the star of Shrinking Satellite in Hurry-Scurry Galaxy without jumping.", CHALLENGES, 5, 575154, K_RUN, "BreakDownPlanetGalaxy", 1, 25),
    C1("flipswitch_ground", "Walk It Off", "Take the star of Painting the Planet Yellow in Flipswitch Galaxy without jumping.", CHALLENGES, 5, 581170, K_RUN, "FlipPanelExGalaxy", 1, 26),
    C1("fiery_dino", "Not a Scratch", "Beat Fiery Dino Piranha in Melty Molten Galaxy without a hit.", CHALLENGES, 10, 580460, K_RUN, "HellProminenceGalaxy", 3, 27),
    C1("star_bit_1up", "Bits Add Up", "Collect 50 Star Bits in one galaxy run: a life from them.", CHALLENGES, 2, 569612, K_LIVE, NULL, L_BITS, 50),
    // As the set writes them (ach_ra.c): known once logged in to RetroAchievements
    C1("spin_lesson", "Spin Lesson", "Learn the spin from the Luma, as Mario.", STORY, 2, 557404, K_RA, NULL, 0, 0),
    C1("comet_caller", "Comet Caller", "Feed the purple Luma to bring a comet or move one.", GALAXIES, 2, 571162, K_RA, NULL, 0, 0),
    C1("mail_call", "Mail Call", "Get 1-Up Mushrooms from a letter.", GALAXIES, 2, 569611, K_RA, NULL, 0, 0),
    C1("treasure_hold", "Treasure Hold", "Find the treasure room on Kamella's airship.", CHALLENGES, 5, 558812, K_RA, NULL, 0, 0),
    C1("volcano_bits", "Volcano Floor", "Gather 30 Star Bits at the bottom of the volcano in Melty Molten Galaxy.", CHALLENGES, 5, 558816, K_RA, NULL, 0, 0),
    C1("rupee_bits", "Rupee Bits", "From up high, collect the Star Bits laid out like a currency from another world.", CHALLENGES, 5, 579667, K_RA, NULL, 0, 0),
    C1("library_coins", "Bookworm's Purse", "Take every one of the 48 coins in the haunted mansion's hidden library.", GALAXIES, 5, 558811, K_RA, NULL, 0, 0),
    C1("purple_none", "Purple Pacifist", "Get to the end of Battlestation's Purple Coins in Dreadnought Galaxy with no purple coin taken.", CHALLENGES, 10, 558817, K_RA, NULL, 0, 0),
    C1("sweet_walk", "Sweet Tooth, No Star", "Reach Sweet Sweet Galaxy without a launch star.", CHALLENGES, 3, 558883, K_RA, NULL, 0, 0),
    C1("roof_no_pipe", "Roof Access", "Take the star of Luigi on the Roof without going into the orange pipe.", CHALLENGES, 5, 574406, K_RA, NULL, 0, 0),
    C1("swamp_bits", "Bubble Bits", "Gather 40 Star Bits on the launch to the second area of Through the Poison Swamp in Bubble Breeze Galaxy.", CHALLENGES, 5, 575010, K_RA, NULL, 0, 0),
    C1("tree_1up", "Treetop Life", "Take the 1-Up Mushroom at the top of a tall tree in Gold Leaf Galaxy.", GALAXIES, 3, 576047, K_RA, NULL, 0, 0),
    C1("boulder_bits", "Underground Haul", "Gather 54 Star Bits in the hidden pipe room on Honeyhive Galaxy's first planet, without the Rainbow Star.", CHALLENGES, 5, 576484, K_RA, NULL, 0, 0),
    C1("stone_leap", "Blind Jump", "Jump from the high ground near the start to the 1-Up Mushroom by the Cyclone Stone's turning platforms, and live.", CHALLENGES, 5, 576869, K_RA, NULL, 0, 0),
    C1("core_1up", "Behind the Lift", "Take the 1-Up Mushroom hidden behind the elevator in Freezeflame's Blistering Core.", GALAXIES, 5, 576872, K_RA, NULL, 0, 0),
    C1("torus_1ups", "Donut Lives", "Take both 1-Up Mushrooms on the donut planet in Gusty Garden Galaxy.", GALAXIES, 3, 576873, K_RA, NULL, 0, 0),
    C1("plant_1ups", "Factory Spares", "Take all four 1-Up Mushrooms in Bowser's Dark Matter Plant without losing a life.", CHALLENGES, 5, 577067, K_RA, NULL, 0, 0),
    C1("toy_launch_bits", "Twin Launch", "Gather 30 Star Bits on the launch off the first planet of Mario Meets Mario in Toy Time Galaxy, before landing.", CHALLENGES, 5, 577325, K_RA, NULL, 0, 0),
    C1("plant_bowser", "Unscathed in the Plant", "Beat Bowser in Bowser's Dark Matter Plant without a hit.", CHALLENGES, 10, 578548, K_RA, NULL, 0, 0),
    C1("beach_notes", "Beach Melody", "Finish the note trail in Sunken Treasure in Beach Bowl Galaxy for its 1-Up Mushroom.", GALAXIES, 5, 578994, K_RA, NULL, 0, 0),
    C1("armada_1up", "Tiny Trampoline", "Take the 1-Up Mushroom on the little trampoline planet in Bowser Jr.'s Airship Armada.", GALAXIES, 5, 578995, K_RA, NULL, 0, 0),
    C1("petari", "Track Record", "Beat a Petari.", CHALLENGES, 5, 579912, K_RA, NULL, 0, 0),
    C1("mini_gateway_coins", "Little Gateway's Coins", "Take all 53 coins on the small Gateway Galaxy planet in Deep Dark Galaxy.", GALAXIES, 5, 580063, K_RA, NULL, 0, 0),
    C1("tree_orbit", "Around the Trunk", "Launch around the giant tree in Gold Leaf Galaxy.", GALAXIES, 5, 580403, K_RA, NULL, 0, 0),
    C1("burrows_bits", "Four Big Coins", "Gather the 30 Star Bits you get for the four large coins in The Dirty Tricks of Major Burrows in Gusty Garden Galaxy.", GALAXIES, 5, 580452, K_RA, NULL, 0, 0),
    C1("spire_1ups", "Lava Spire Lives", "Take both 1-Up Mushrooms on the lava spire in Melty Molten Galaxy.", GALAXIES, 5, 580647, K_RA, NULL, 0, 0),
    C1("labyrinth_1ups", "Live Wires", "Take all three 1-Up Mushrooms in the second area of The Electric Labyrinth in Bubble Blast Galaxy.", GALAXIES, 5, 580651, K_RA, NULL, 0, 0),
    C1("sticky_1ups", "Only One Life", "Take all three 1-Up Mushrooms in A Very Sticky Situation in Sling Pod Galaxy without losing a life.", CHALLENGES, 5, 580652, K_RA, NULL, 0, 0),
    C1("reactor_1ups", "Stocked for the End", "Take all seven 1-Up Mushrooms in Bowser's Galaxy Reactor without losing a life in the star.", CHALLENGES, 10, 580847, K_RA, NULL, 0, 0),
    C1("pillar_1ups", "Pillar Spring", "Take both 1-Up Mushrooms above the first pillar on the right in the last area of Watch Your Step in Matter Splatter Galaxy.", CHALLENGES, 10, 581177, K_RA, NULL, 0, 0),
};
static const RunRule k_rules1[] = {
    {120, -1, -1, 0, 0, 0, 0, 0, 0x0, -1, 0, -1, 0, W_ANY},  // dino_speed
    {90, -1, -1, 0, 0, 0, 0, 0, 0x0, -1, 0, -1, 0, W_ANY},  // omelet
    {140, -1, -1, 0, 0, 0, 0, 0, 0x0, -1, 0, -1, 0, W_ANY},  // pull_star_speed
    {60, -1, -1, 0, 0, 0, 0, 0, 0x0, -1, 0, -1, 0, W_ANY},  // spacewalk
    {50, -1, -1, 0, 0, 0, 0, 0, 0x0, -1, 0, -1, 0, W_ANY},  // sticky
    {60, -1, -1, 0, 0, 0, 0, 0, 0x0, -1, 0, -1, 0, W_ANY},  // swim_test
    {60, -1, -1, 0, 0, 0, 0, 0, 0x0, -1, 0, -1, 0, W_ANY},  // mansion_fast
    {180, -1, -1, 0, 0, 0, 0, 0, 0x0, -1, 0, -1, 0, W_ANY},  // sandblast
    {150, -1, -1, 0, 0, 0, 0, 0, 0x0, -1, 0, -1, 0, W_ANY},  // woods_purple
    {150, -1, -1, 0, 0, 0, 0, 0, 0x0, -1, 0, -1, 0, W_ANY},  // topman_speed
    {120, -1, -1, 0, 0, 0, 0, 0, 0x0, -1, 0, -1, 0, W_ANY},  // luigi_purple_fast
    {40, -1, -1, 0, 0, 0, 0, 0, 0x0, -1, 0, -1, 0, W_ANY},  // clouds_fast
    {0, -1, -1, 125, 0, 0, 1, 0, 0x0, -1, 0, -1, 0, W_ANY},  // clouds_bits
    {0, -1, -1, 80, 0, 0, 0, 0, 0x0, -1, 0, -1, 0, W_ANY},  // mansion_bits
    {0, -1, -1, 250, 0, 0, 1, 0, 0x0, -1, 0, -1, 0, W_ANY},  // sticky_wall_bits
    {0, -1, -1, 0, 100, 0, 0, 0, 0x0, -1, 0, -1, 0, W_ANY},  // gizmo_coins
    {0, -1, -1, 0, 0, 125, 0, 0, 0x0, -1, 0, -1, 0, W_ANY},  // cube_purple
    {0, -1, -1, 0, 0, 150, 0, 0, 0x0, -1, 0, -1, 0, W_ANY},  // luigi_purple_all
    {0, -1, -1, 0, 0, 0, 0, 0, 0x0, 4, 0, -1, 0, W_ANY},  // snack_bee
    {0, -1, -1, 0, 0, 0, 1, 0, 0x20, -1, 0, -1, 0, W_MARIO},  // mecha_no_spring
    {0, -1, -1, 0, 0, 0, 0, 0, 0x20, -1, 0, -1, 0, W_LUIGI},  // cake_lane_luigi
    {0, -1, -1, 0, 0, 0, 1, 0, 0x0, -1, 0, 3, 2, W_ANY},  // brrr_ice
    {0, -1, -1, 0, 0, 0, 0, 0, 0x0, -1, 0, 2, 2, W_ANY},  // core_fire
    {0, -1, -1, 0, 0, 0, 0, 0, 0x0, 4, 0, 4, 1, W_ANY},  // rain_bee
    {0, -1, -1, 0, 0, 0, 0, 0, 0x0, 4, 0, 4, 1, W_ANY},  // bugaboom_bee
    {0, 0, -1, 0, 0, 0, 0, 0, 0x0, -1, 0, -1, 0, W_ANY},  // satellite_ground
    {0, 0, -1, 0, 0, 0, 0, 0, 0x0, -1, 0, -1, 0, W_ANY},  // flipswitch_ground
    {0, -1, -1, 0, 0, 0, 0, 1, 0x0, -1, 0, -1, 0, W_ANY},  // fiery_dino
};

// ================================================================== Super Mario Galaxy 2
enum { G2_STORY, G2_STARS, G2_WORLDS, G2_SPEED, G2_MORE, G2_CHALLENGES };
static const char *const k_groups2[] = {"Story", "Stars and medals", "Worlds", "Speedruns", "Records", "Challenges", NULL};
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
    C2("bank_9999", "Savings Account", "Deposit 9,999 Star Bits with Banktoad.", STARS, 10, 561653, K_BANK, NULL, 9999, 0),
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
    C2("dig_fast", "Dig Deep, Dig Fast", "Take the Silver Stars Down Deep star in Spin-Dig Galaxy in under 2 minutes.", CHALLENGES, 10, 562036, K_BEST, "DigMineGalaxy", 2, 7200),
    C2("twin_falls_fast", "Up the Falls", "Take the Twin Falls Hideaway star in Cosmic Cove Galaxy in under 1:20.", CHALLENGES, 5, 562052, K_BEST, "StarCreekGalaxy", 1, 4800),
    C2("weird_side_fast", "Upside Sprint", "Take the star of A Walk on the Weird Side in Upside Dizzy Galaxy in under 1:15.", CHALLENGES, 10, 562747, K_BEST, "ChaosGravityGalaxy", 1, 4500),
    C2("ledge_hammer_fast", "Hammer Time", "Take the star of The Ledge Hammer Trap in Clockwork Ruins Galaxy in under 40 seconds.", CHALLENGES, 5, 562756, K_BEST, "AncientExcavationGalaxy", 3, 2400),
    C2("clones_fast", "One Step Ahead", "Take the Cosmic Clone Wall Jumpers star in Flip-Out Galaxy in under 1:45.", CHALLENGES, 10, 562773, K_BEST, "SwitchMoveBlockGalaxy", 2, 6300),
    C2("shake_fast", "Steady Hands", "Take the star of Think Before You Shake in Flip-Swap Galaxy in under a minute, without spinning.", CHALLENGES, 5, 562043, K_RUN, "RedBlueExGalaxy", 1, 0),
    C2("falls_coins", "Falls Fortune", "Take the Hightail Falls Speed Run star with 53 or more coins.", CHALLENGES, 10, 562050, K_RUN, "BigWaterFallGalaxy", 2, 1),
    C2("fluzzard_bits", "Flight Snacks", "Take the star of Fluzzard's First Flight in Wild Glide Galaxy with 60 or more Star Bits and no life lost.", CHALLENGES, 5, 562053, K_RUN, "JungleGliderGalaxy", 1, 2),
    C2("lava_lair_coins", "Lair Loot", "Take the Lava Lair Speed Run star in Bowser's Lava Lair with 14 or more coins.", CHALLENGES, 10, 562058, K_RUN, "VsKoopaLv1Galaxy", 2, 3),
    C2("corridor_ground", "Tiptoe", "Take the star of Sneaking Down the Creepy Corridor in Haunty Halls Galaxy without jumping.", CHALLENGES, 10, 562065, K_RUN, "GhostConveyorGalaxy", 2, 4),
    C2("masterpiece_coins", "Rolling in Coins", "Take the Masterpiece Speed Run star in Rolling Masterpiece Galaxy with 31 or more coins.", CHALLENGES, 25, 562067, K_RUN, "TamakoroPlanetGalaxy", 2, 5),
    C2("beep_jumps", "On the Beat", "Take the star of Step to the Beep in Beat Block Galaxy jumping no more than twice.", CHALLENGES, 5, 562373, K_RUN, "TimerSwitchingPlatformGalaxy", 1, 6),
    C2("wigglers_coins", "Wiggle Room", "Take the Big Wigglers Speed Run star in Supermassive Galaxy with 30 or more coins.", CHALLENGES, 5, 562735, K_RUN, "BigGalaxy", 2, 7),
    C2("chompworks_no_spring", "Springless", "Take the star of Spring into the Chompworks in Chompworks Galaxy without a Spring Mushroom.", CHALLENGES, 10, 562739, K_RUN, "WanwanFactoryGalaxy", 2, 8),
    C2("swamp_jumps", "Swamp Stroll", "Take the star of The Star in the Sinking Swamp in Boo Moon Galaxy jumping no more than once.", CHALLENGES, 5, 562746, K_RUN, "TeresaLabyrinthGalaxy", 3, 9),
    C2("feathers_full", "Smooth Landing", "Take the Fastest Feathers in the Galaxy star in Fleet Glide Galaxy with 6 health.", CHALLENGES, 3, 562748, K_RUN, "ChallengeGliderGalaxy", 2, 10),
    C2("rolling_lane_bits", "Rolling Haul", "Take the star of A Stroll Down Rolling Lane in Melty Monster Galaxy with 150 or more Star Bits and no life lost.", CHALLENGES, 10, 562755, K_RUN, "TwisterTowerGalaxy", 2, 11),
    C2("battle_belt_no_fire", "Cold Belt", "Take any star in Battle Belt Galaxy without a Fire Flower.", CHALLENGES, 3, 562758, K_RUN, "MagicGalaxy", 0, 12),
    C2("octo_coins", "Octo Pocket", "Take the Dark Octo-Army Romp star in Flash Black Galaxy with 32 or more coins.", CHALLENGES, 10, 562759, K_RUN, "MemoryRoadGalaxy", 2, 13),
    C2("mario_squared_jumps", "One Hop", "Take the star of Make Mario a Star in Mario Squared Galaxy jumping no more than once.", CHALLENGES, 5, 562762, K_RUN, "MarioOnMarioGalaxy", 1, 14),
    C2("twisty_bits", "Turning Bits", "Take the star of Turning Turning Double Time in Twisty Trials Galaxy with 122 or more Star Bits and no life lost.", CHALLENGES, 5, 562764, K_RUN, "SecretAthleticGalaxy", 2, 15),
    C2("throwback_no_hits", "Untouched", "Take the Throwback Throwdown star in Boss Blitz Galaxy without a hit.", CHALLENGES, 10, 562767, K_RUN, "KingOfKingsGalaxy", 1, 16),
    C2("rightside_coins", "Upside Riches", "Collect 130 or more coins in one run in Rightside Down Galaxy.", CHALLENGES, 10, 562044, K_LIVE, "AbekobeGalaxy", L_COINS, 130),
    C2("starshine_coins", "Beach Budget", "Collect 112 or more coins in one run in Starshine Beach Galaxy.", CHALLENGES, 10, 562738, K_LIVE, "TropicalResortGalaxy", L_COINS, 112),
    C2("gauntlet_coins", "Gauntlet Gold", "Collect 48 or more coins in one run in Bowser's Gravity Gauntlet.", CHALLENGES, 5, 562742, K_LIVE, "VsKoopaGravityGalaxy", L_COINS, 48),
    C2("bonus_pair", "Double Up", "Earn a life from 100 Star Bits and another from 100 coins in the same run.", CHALLENGES, 5, 561562, K_LIVE, NULL, L_BONUS_PAIR, 100),
    // As the set writes them (ach_ra.c): known once logged in to RetroAchievements
    C2("passengers_8", "All Aboard", "Bring 8 passengers on board Starship Mario.", STARS, 3, 561651, K_RA, NULL, 0, 0),
    C2("passengers_15", "Full Starship", "Bring 15 passengers on board Starship Mario.", STARS, 5, 561652, K_RA, NULL, 0, 0),
    C2("supermassive_lives", "Ten-Up", "Earn 10 extra lives in a row in Supermassive Galaxy.", CHALLENGES, 3, 561852, K_RA, NULL, 0, 0),
    C2("sandy_1ups", "Against the Sand", "Take the three 1-Up Mushrooms at the end of the first planet of Sailing the Sandy Seas in Slipsand Galaxy.", CHALLENGES, 5, 561853, K_RA, NULL, 0, 0),
    C2("trunk_no_purple", "No Purple, Please", "Reach the end of the slide in Tall Trunk's Purple Coins without one purple coin.", CHALLENGES, 10, 562063, K_RA, NULL, 0, 0),
    C2("pikante_cloud", "Cool Head", "Take the star of Prince Pikante's Peppery Mood in Shiverburn Galaxy as Cloud Mario.", CHALLENGES, 5, 562745, K_RA, NULL, 0, 0),
    C2("rainbow_purple", "Over the Rainbow", "Gather all 110 purple coins in Purple Coins on the Rainbow Road in Rolling Coaster Galaxy.", CHALLENGES, 10, 562763, K_RA, NULL, 0, 0),
    C2("pipe_room", "Bonus Room Sweep", "Take every coin in a Warp Pipe bonus room and earn three extra lives.", CHALLENGES, 3, 561564, K_RA, NULL, 0, 0),
    C2("throwback_1ups", "No Teleporter Needed", "Clear the teleporter gauntlet in Throwback Galaxy and take its three 1-Up Mushrooms without going into the teleporter.", CHALLENGES, 3, 562757, K_RA, NULL, 0, 0),
    C2("lava_bowser", "Light Steps in the Lava Lair", "Beat Bowser in Bowser's Lava Lair without a hit, ground-pounding no more than four times.", CHALLENGES, 10, 561854, K_RA, NULL, 0, 0),
    C2("gauntlet_bowser", "Light Steps in the Gauntlet", "Beat Bowser in Bowser's Gravity Gauntlet without a hit, ground-pounding no more than four times.", CHALLENGES, 10, 561900, K_RA, NULL, 0, 0),
    C2("generator_bowser", "Light Steps at the Generator", "Beat Bowser in Bowser's Galaxy Generator without a hit, ground-pounding no more than eight times.", CHALLENGES, 10, 561951, K_RA, NULL, 0, 0),
    C2("gobblegut_spins", "Six Spins for Gobblegut", "Take Gobblegut's Aching Belly in Bowser Jr.'s Fiery Flotilla spinning no more than six times in the fight (by the launch star).", CHALLENGES, 5, 562048, K_RA, NULL, 0, 0),
    C2("flipsville_pounds", "Soft Landings", "Take Flip-Flopping in Flipsville ground-pounding no more than eight times.", CHALLENGES, 5, 562737, K_RA, NULL, 0, 0),
    C2("squizzard_fire", "Sixteen Fireballs", "Take Squizzard's Sandy Sinkhole in Slipsand Galaxy throwing no more than 16 fireballs in the fight.", CHALLENGES, 5, 562744, K_RA, NULL, 0, 0),
    C2("generator_no_yoshi", "Solo Assault", "Take the Grand Star of Bowser's Fortified Fortress in Bowser's Galaxy Generator without Yoshi.", CHALLENGES, 10, 562761, K_RA, NULL, 0, 0),
};
static const RunRule k_rules2[] = {
    {60, -1, 0, 0, 0, 0, 0, 0, 0x0, -1, 0, -1, 0, W_ANY},  // shake_fast
    {0, -1, -1, 0, 53, 0, 0, 0, 0x0, -1, 0, -1, 0, W_ANY},  // falls_coins
    {0, -1, -1, 60, 0, 0, 1, 0, 0x0, -1, 0, -1, 0, W_ANY},  // fluzzard_bits
    {0, -1, -1, 0, 14, 0, 0, 0, 0x0, -1, 0, -1, 0, W_ANY},  // lava_lair_coins
    {0, 0, -1, 0, 0, 0, 0, 0, 0x0, -1, 0, -1, 0, W_ANY},  // corridor_ground
    {0, -1, -1, 0, 31, 0, 0, 0, 0x0, -1, 0, -1, 0, W_ANY},  // masterpiece_coins
    {0, 2, -1, 0, 0, 0, 0, 0, 0x0, -1, 0, -1, 0, W_ANY},  // beep_jumps
    {0, -1, -1, 0, 30, 0, 0, 0, 0x0, -1, 0, -1, 0, W_ANY},  // wigglers_coins
    {0, -1, -1, 0, 0, 0, 0, 0, 0x20, -1, 0, -1, 0, W_ANY},  // chompworks_no_spring
    {0, 1, -1, 0, 0, 0, 0, 0, 0x0, -1, 0, -1, 0, W_ANY},  // swamp_jumps
    {0, -1, -1, 0, 0, 0, 0, 0, 0x0, -1, 6, -1, 0, W_ANY},  // feathers_full
    {0, -1, -1, 150, 0, 0, 1, 0, 0x0, -1, 0, -1, 0, W_ANY},  // rolling_lane_bits
    {0, -1, -1, 0, 0, 0, 0, 0, 0x4, -1, 0, -1, 0, W_ANY},  // battle_belt_no_fire
    {0, -1, -1, 0, 32, 0, 0, 0, 0x0, -1, 0, -1, 0, W_ANY},  // octo_coins
    {0, 1, -1, 0, 0, 0, 0, 0, 0x0, -1, 0, -1, 0, W_ANY},  // mario_squared_jumps
    {0, -1, -1, 122, 0, 0, 1, 0, 0x0, -1, 0, -1, 0, W_ANY},  // twisty_bits
    {0, -1, -1, 0, 0, 0, 0, 1, 0x0, -1, 0, -1, 0, W_ANY},  // throwback_no_hits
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
    case K_RACE: {
        const int t = gx_value(a->n) << 16 | gx_value(a->n + 1);
        return t > 0 && t < a->n2;
    }
    case K_BEST: {
        const uint32_t t = gx_best_time(a->s, a->n);
        return t > 0 && t < (uint32_t)a->n2;
    }
    case K_RUN: return false;  // (ach_on_clear)
    case K_RA: return false;   // (ach_ra.c)
    case K_BANK: *have = gx_bank(), *need = a->n; return *have >= *need;
    case K_LIVE: {
        const GxRun *r = gx_run();
        if (!r || (a->s && strcmp(a->s, r->stage))) return false;
        if (a->n == L_BONUS_PAIR) return r->most_coins >= 100 && r->most_bits >= 100;
        *have = a->n == L_COINS ? r->most_coins : r->most_bits, *need = a->n2;
        return *have >= *need;
    }
    case K_SPECIAL:
        if (g == 0 && a->n == S_TOAD_SHOP) return (gx_stars("HoneyBeeKingdomGalaxy") & 1) && g1_total() >= 7;
        if (g == 0 && a->n == S_LIBRARY) return gx_value(10) == 0 && (gx_stars("KoopaBattleVs1Galaxy") & 1);
        if (g == 1 && a->n == 2) return (gx_stars("DimensionBigCastleGalaxy") & 1) && (gx_galaxy_flags("DimensionBigCastleGalaxy") & 1);
        return false;
    default: return false;
    }
}

// A star collected (runtime/hle/galaxy.c): the run challenges it meets are earned
static bool rule_met(const RunRule *r, const GxClear *c) {
    if (r->max_s > 0 && c->frames >= (uint32_t)(r->max_s * 60)) return false;
    if ((r->max_jumps >= 0 && c->jumps > r->max_jumps) || (r->max_spins >= 0 && c->spins > r->max_spins)) return false;
    if (c->bits < r->min_bits || c->coins < r->min_coins || c->purple < r->min_purple) return false;
    if ((r->no_death && c->deaths) || (r->no_hits && c->hits) || (c->modes & r->never)) return false;
    if ((r->mode_now >= 0 && c->mode != r->mode_now) || (r->health_now && c->health != r->health_now)) return false;
    if (r->mode_max >= 0 && c->entered[r->mode_max] > r->mode_max_n) return false;
    return whose(r->who);
}
void ach_on_clear(const GxClear *c) {
    int g = ach_game_now(), n;
    const Ach *l = ach_list(g, &n);
    for (int i = 0; i < n; i++) {
        const Ach *a = &l[i];
        if (a->kind != K_RUN || strcmp(a->s, c->galaxy) || (a->n && a->n != c->star)) continue;
        const RunRule *r = g ? &k_rules2[a->n2] : &k_rules1[a->n2];
        if (rule_met(r, c)) ach_award(g, i, "a star's run");
        else LOG("[achievement] %s: not this time\n", a->info.id);
    }
}
bool ach_list_is_ra(int g, int i) {
    int n;
    const Ach *l = ach_list(g, &n);
    return i >= 0 && i < n && l[i].kind == K_RA;
}
