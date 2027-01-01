// Gang Territories: live rules, tags and default amounts. Times are gameplay ms.
// Balance in common.hpp and the gang/zone JSON supply the configurable defaults.
#include "rules.hpp"
#include <algorithm>

namespace gt {
constexpr uint32_t HASH_MICRO_SMG = 0x241C85A2; // Wortham W-10
constexpr uint32_t HASH_AK47 = 0x5DD5E66D;      // Kozlov KZ-59
constexpr uint32_t HASH_BAT = 0x29E48687; // ViceMenu Baseball Bat, WEAPONSPEC_MELEE_BAT_DEFAULT
constexpr uint32_t HASH_PISTOL_38 = 0xA0F6D6A7;
constexpr uint32_t HASH_PISTOL = 0x63701876;
constexpr uint32_t HASH_SHOTGUN = 0xF6A49C8C;
constexpr uint32_t HASH_SMG = 0x9B877501;
constexpr uint32_t HASH_SMG_HEAVY = 0x42A2194A;
constexpr uint32_t HASH_RIFLE = 0x298D4E30;


// ---- Tags -----------------------------------------------------------------

constexpr const char* TAG_PLAYER_GANG = "SAN4SAN";
constexpr const char* TAG_PLAYER_MEMBER_JASON = "Jason";
constexpr const char* TAG_PLAYER_MEMBER_LUCIA = "Lucia";

constexpr const char* TAG_PTT = "PTT";
constexpr const char* TAG_SAN4SAN = "SAN4SAN";
constexpr const char* TAG_FINAL_CHAPTER = "FINAL_CHAPTER";
constexpr const char* TAG_MARABUNTA = "MARABUNTA";
constexpr const char* TAG_KOLT = "KOLT";
constexpr const char* TAG_GUARDIA = "GUARDIA";
constexpr const char* TAG_POLILLA = "POLILLA";
constexpr const char* TAG_KINGFISHERS = "KINGFISHERS";
constexpr const char* TAG_BALKAN = "BALKAN";

constexpr const char* TAG_ZONE_WEST = "key_lento_west";
constexpr const char* TAG_ZONE_EAST = "key_lento_east";
constexpr const char* TAG_ZONE_SOUTH = "key_lento_south";

constexpr const char* TAG_KIND_STREET = "street";
constexpr const char* TAG_KIND_ORG = "organization";

constexpr const char* TAG_REL_LIKE = "LIKE";
constexpr const char* TAG_REL_HATE = "HATE";
constexpr const char* TAG_REL_IGNORE = "IGNORE";
constexpr const char* TAG_GROUP_PLAYER = "PLAYER";

constexpr const char* TAG_FILL_PLAYER = "blip_style_companion";
// Rival fill: the controlling gang's configured circle style, on the polygon.
constexpr const char* TAG_FILL_WAR = "BLIP_STYLE_WANTED_RADIUS";
constexpr const char* TAG_FILL_NONE = "blip_style_area";
constexpr const char* TAG_BLIP_SHORT_RANGE = "blip_modifier_short_range";
constexpr const char* TAG_BLIP_NULL = "blip_null";
constexpr const char* TAG_ENEMY_MARK = "blip_style_heat_vehicle";

constexpr const char* TAG_STATUS_HOLD = "hold";
constexpr const char* TAG_STATUS_WAR = "war";
constexpr const char* TAG_STATUS_NONE = "NONE";
constexpr const char* TAG_STATUS_CONTESTED = "Contested";

constexpr const char* TAG_CAR_EMPEROR = "emperor";
constexpr const char* TAG_CAR_PRIMO = "primo";
constexpr const char* TAG_CAR_BUCCANEER = "buccaneer";
constexpr const char* TAG_CAR_CHINO = "chino";
constexpr const char* TAG_CAR_MANANA = "manana";
constexpr const char* TAG_BIKE_SANCHEZ = "sanchez";

constexpr const char* TAG_WEAPON_BAT = "BAT";
constexpr const char* TAG_WEAPON_PISTOL_38 = "PISTOL_38";
constexpr const char* TAG_WEAPON_PISTOL = "PISTOL";
constexpr const char* TAG_WEAPON_SHOTGUN = "SHOTGUN";
constexpr const char* TAG_WEAPON_SMG = "SMG";
constexpr const char* TAG_WEAPON_SMG_HEAVY = "SMG_HEAVY";
constexpr const char* TAG_WEAPON_RIFLE = "RIFLE";

constexpr int COLOR_PTT[3] = {57, 255, 120};
constexpr int COLOR_SAN4SAN[3] = {220, 180, 40};
constexpr int COLOR_FINAL_CHAPTER[3] = {180, 80, 20};
constexpr int COLOR_MARABUNTA[3] = {30, 80, 200};
constexpr int COLOR_KOLT[3] = {200, 200, 210};
constexpr int COLOR_GUARDIA[3] = {200, 30, 30};
constexpr int COLOR_POLILLA[3] = {80, 20, 90};
constexpr int COLOR_KINGFISHERS[3] = {90, 140, 40};
constexpr int COLOR_BALKAN[3] = {120, 20, 20};


// Ownership: a unique strongest gang holds the zone. A tie is contested.
// Defense (war.cpp): roll every 30–50 min while idle; choose one adjacent (<=90 m)
// rival -> San4San pair. No rival source means no invasion. A red ! and
// wanted-radius polygon start ONE five-minute deadline, including travel.
//   Enter the actual polygon -> three road cars and 8–12 attackers.
//   Wasted/busted before spawning -> cancel. After spawning -> loss.
//   Timeout -> transfer turf to attacker, -30 respect (minimum zero).
//   Eliminate the attackers -> retain turf, +10 strength (cap 55).
// Missions suspend population, fighting, recruitment and income. Abandon
// interrupted encounters without penalty; no attacks for five minutes after.
uint32_t defendWeapon(int index) {
    static constexpr uint32_t weapons[] = {HASH_SHOTGUN, HASH_PISTOL, HASH_SMG, HASH_SMG_HEAVY};
    return weapons[index % 4];
}

// LLM PROMPT [start](YET TO BE CLASSIFIED BY A CERTIFYING AUTHORITY) description: Price one stash supply purchase at Jason's House. 2027-01-01.
int stashPrice() { return 250; }
// LLM PROMPT [start](YET TO BE CLASSIFIED BY A CERTIFYING AUTHORITY) description: Set the cash recovered from a beaten gang patrol. 2027-01-01.
int patrolSupply() { return 150; }
// LLM PROMPT [start](YET TO BE CLASSIFIED BY A CERTIFYING AUTHORITY) description: Map each gang to a start index in the existing car list. 2027-01-01.
int gangCarOffset(const std::string& gang) {
    static const char* gangs[] = {"PTT", "SAN4SAN", "FINAL_CHAPTER", "MARABUNTA", "KOLT",
                                  "GUARDIA", "POLILLA", "KINGFISHERS", "BALKAN"};
    for (int i = 0; i < 9; ++i)
        if (gang == gangs[i]) return i;
    return 0;
}
// LLM PROMPT [start](YET TO BE CLASSIFIED BY A CERTIFYING AUTHORITY) description: Organizations do not use the street gang bike. 2027-01-01.
bool gangUsesBike(const std::string& kind) { return kind != "organization"; }
// LLM PROMPT [end]
// LLM PROMPT [end]
// LLM PROMPT [end]
// LLM PROMPT [end]

// Offense: kill three rival foot soldiers in this enemy turf. The player can
// be on foot or in a car. A gang member's kill also counts when that member
// is close to the player. Patrol drivers and passengers never count.
// Recruited members on foot do not shoot rivals until the first wave begins.
// Recruited members sitting in a car may shoot before that.
// Keep a rolling interval: a kill exactly five minutes old no longer counts.
void KillWindow::expire(uint32_t now) {
    times.erase(std::remove_if(times.begin(), times.end(), [now](uint32_t t) {
        return now - t >= killWindowMs;
    }), times.end());
}

bool KillWindow::record(const std::string& owner, uint32_t now) {
    if (owner != gang) {
        times.clear();
        gang = owner;
    }
    expire(now);
    times.push_back(now);
    return times.size() >= requiredKills;
}

// Density uses the controlling gang's strength at the start, not player
// respect or the percentage of the whole map owned. Map layers = tier + 1.
int density(int strength) { return strength >= 50 ? 2 : strength >= 30 ? 1 : 0; }
const char* densityLabel(int tier) {
    static constexpr const char* names[] = {"Light", "Moderate", "Heavy"};
    return names[tier];
}

// Street spawns (placement.cpp): reject interiors and any ped more than 2 m
// above or below the player. Check the landing again after ground snapping.
// Failed placements are retried without consuming an enemy slot.
//
// LLM PROMPT [start](YET TO BE CLASSIFIED BY A CERTIFYING AUTHORITY) description: Scale war wave size by light, moderate, and heavy turf. 2027-01-01.
// Light waves stay at 8. Moderate waves are 8, 10, then 10. Heavy waves are 8, 10, then 12.
// LLM PROMPT [end]
// Ten-second breaks. Use small groups if the whole wave won't fit off camera.
// One distant survivor may be skipped once all reinforcements have arrived.
// Downed enemies stop counting when their markers disappear. Live enemies
// stranded for 12 seconds regroup on the street without adding a kill.
// Wanted stars can fall but cannot rise. Leave: 10s warning, 30s failure.
// Capture and +45 respect only after wave three; no early ownership change.
// LLM PROMPT [start](YET TO BE CLASSIFIED BY A CERTIFYING AUTHORITY) description: Return 8, 10, or 12 wave members from the defense tier. 2027-01-01.
int waveSize(int tier, int wave) {
    if (tier < 0) tier = 0;
    if (tier > 2) tier = 2;
    if (wave <= 1) return 8;
    if (wave == 2) return tier == 0 ? 8 : 10;
    return tier == 0 ? 8 : tier == 1 ? 10 : 12;
}
// LLM PROMPT [end]

bool waveCleared(int living, int nearby, int pending, int allowedStrays) {
    return pending == 0 && nearby == 0 && living <= std::min(1, allowedStrays);
}

// GTA VI equivalents: Wortham W-10 (Micro SMG), VF5 (SMG), Kozlov KZ-59 (AK-47).
// Wave 1: bats, pistols, and Micro SMGs. Heavy turf adds a few SMGs.
// Wave 2: Micro SMGs in light turf; SMGs and AK-47s in tougher hoods.
// Wave 3: mostly AK-47s, with a few SMGs.
uint32_t waveWeapon(int tier, int wave, int index) {
    constexpr auto bat = HASH_BAT, pistol = HASH_PISTOL, micro = HASH_MICRO_SMG;
    constexpr auto smg = HASH_SMG, rifle = HASH_AK47;
    if (tier < 0) tier = 0;
    if (tier > 2) tier = 2;
    if (wave <= 1) {
        if (tier == 2 && index % 4 == 3) return smg;
        static constexpr uint32_t first[] = {bat, pistol, micro};
        return first[index % 3];
    }
    if (wave == 2) {
        if (tier == 0) return micro;
        return index % 2 ? rifle : smg;
    }
    return index % 4 == 0 ? smg : rifle;
}

// Vehicles (spawn.cpp + vehicles.cpp): road nodes, nearest paint to the controlling gang,
// refresh parked stock each game date. Rival doors stay locked. E at the
// trunk gives body armor and a weapon once per car. Large, heavy turf can
// roll one independent driver + gunner patrol (35 m range, four minutes).
// Patrol occupants are never counted toward clearing a wave.

// Street presence: a rival zone keeps 3–6 members before a war. San4San turf
// keeps 8–12. Members walk in groups of 3 or 4, and sometimes 2. The leader
// wanders and the others follow.

// Crew
// look recruit: look at a San4San member, RECRUITE, under recruitCap
// horn recruit: player in a vehicle, horn, zone dominant is player gang, within 22 m
// recruited crew is capped at 3, including horn recruits and the bike rider
// recruits follow the player and fight rivals within 55 m
// while player and recruit are both in the player car, recruit health is 5x
// recruit death: respect -5

// Recruit cap by respect
// respect > 80 -> 7
// respect > 60 -> 6
// respect > 40 -> 5
// respect > 20 -> 4
// respect > 10 -> 3
// respect > 1 -> 2
// else 0
// cap is then limited by 7

// Respect tier
// respect >= 80 -> 4
// respect >= 60 -> 3
// respect >= 40 -> 2
// respect >= 20 -> 1
// else 0
// zone cars = 1 + tier
// zone bike = 1 if respect >= 20 and the gang is a street gang, else 0
// ambient accuracy = 40 + tier * 8

// Weapons by respect tier
// tier 0: PISTOL_38, PISTOL
// tier 1: PISTOL, SHOTGUN
// tier 2: SHOTGUN, SMG
// tier 3: SMG, SMG_HEAVY
// tier 4: SMG_HEAVY, RIFLE

// Income
// every 20 s, if gangs_active:
//   cash += 50 * zones held by the player gang
// LLM PROMPT [start](YET TO BE CLASSIFIED BY A CERTIFYING AUTHORITY) description: Note the Jason's House stash purchase. 2027-01-01.
// At the Jason's House bin bags, E buys armor and a respect-tier gun for stashPrice.
// If respect can fall by 5 without losing the current respect tier or the bike, the crew also gets that gun.
// LLM PROMPT [end]


// Save: strength by info_id, cash, respect and remaining attack delay.
// New games start at 20 respect; saved losses survive reloads.

// A vanished map blip is not a save load. If the gang we spawned is still
// alive, redraw the map and keep them. Forget handles only when they are gone.
Recover recoverWorld(bool timerJump, bool blipsGone, bool populated) {
    if (!timerJump && !blipsGone) return Recover::None;
    if (populated) return blipsGone ? Recover::Redraw : Recover::None;
    return Recover::Forget;
}
}  // namespace gt

uint32_t weaponHash(const std::string& name) {
    if (name == "MICRO_SMG") return gt::HASH_MICRO_SMG;
    if (name == "AK47") return gt::HASH_AK47;
    if (name == "BAT") return gt::HASH_BAT;
    if (name == "PISTOL_38") return gt::HASH_PISTOL_38;
    if (name == "PISTOL") return gt::HASH_PISTOL;
    if (name == "SHOTGUN") return gt::HASH_SHOTGUN;
    if (name == "SMG") return gt::HASH_SMG;
    if (name == "SMG_HEAVY") return gt::HASH_SMG_HEAVY;
    if (name == "RIFLE") return gt::HASH_RIFLE;
    return 0;
}
