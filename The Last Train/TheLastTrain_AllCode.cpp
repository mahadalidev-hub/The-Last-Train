#include <algorithm>
#include <cstring>
#include <fstream>
#include <iostream>
#include <string>

using namespace std;

// ============================================================================
// THE LAST TRAIN - Consolidated C++17 source file
// ----------------------------------------------------------------------------
// A text-based rescue game set in a 5-floor building with 4 rooms per floor.
// The player must rescue a passenger and a cat, find the Train Key, and board
// the train before Energy or Time runs out.
//
// The code is split into "modules" (config, state, level, physics, util,
// logger, simulator, switches, viewer interface). Each module has a header part
// (declarations) and an implementation part (definitions). Everything is kept
// in this one file so it can be compiled as a single translation unit.
//
// Text files used by the program (relative to the project folder):
//   data/building.txt     - INPUT : ASCII map of the building shown by "map"
//   out/savegame.txt      - I/O   : written by "save", read by "load"
//   out/game_summary.txt  - OUTPUT: final report written when the game ends
// ============================================================================


// ===== HEADER DECLARATIONS =====


// --- config.h ---
// MODULE: Game configuration.
// Holds every fixed number used by the game (building size, energy/time limits,
// inventory size, maximum score) as named constants. Keeping them in one place
// avoids "magic numbers" scattered through the code and makes balancing the
// game easy: change a value here and it updates everywhere.

constexpr int FLOOR_COUNT = 5;
constexpr int ROOMS_PER_FLOOR = 4;
constexpr int MAX_ENERGY = 100;
constexpr int MAX_TIME = 100;
constexpr int INITIAL_ENERGY = 100;
constexpr int INITIAL_TIME = 75;
constexpr int MAX_INVENTORY = 20;
constexpr int MAX_SCORE = 520;




// --- state.h ---
// MODULE: Game state.
// Defines the Player structure, which stores EVERYTHING that can change during
// play: current floor/room, energy, time, score, the inventory list, and a
// true/false flag for each key event (item collected, clue found, passenger
// rescued, train boarded, mission won/failed, ...). Saving and loading a game
// simply means writing/reading the fields of this structure.

struct Player {
    int floor = 1;
    int room = 1;
    int energy = INITIAL_ENERGY;
    int time = INITIAL_TIME;
    int score = 0;
    char inventory[MAX_INVENTORY][32]{};
    int inventoryCount = 0;
    int emergencyTrips = 3;
    bool masterKey = false, clue4 = false, clue2 = false, clue7 = false;
    bool cabinetUnlocked = false, trainKey = false;
    bool catCarrier = false, catRescued = false;
    bool medicalKit = false, passengerRescued = false;
    bool fuse = false, fuseInstalled = false, liftPass = false;
    bool lift2Active = false, trainBoarded = false;
    bool energyPack1 = false, energyPack2 = false, toolkit = false;
    bool observationToken = false;
    bool missionFailed = false, missionWon = false;
};




// --- level.h ---
// MODULE: Level / building map (declarations).
//   loadBuildingMap     - reads the map text file (data/building.txt) into memory.
//   validateStartingRoom- checks that a floor/room pair lies inside the building.
//   showBuildingMap     - prints the loaded map on the screen.
#include <string>
bool loadBuildingMap(const string& path);
bool validateStartingRoom(int floor, int room);
void showBuildingMap();



// --- physics.h ---
// MODULE: Game "physics" (declarations) - the rules for spending and gaining
// resources.
//   applyCost   - subtracts Energy and Time after an action, then checks failure.
//   addEnergy / addTime - restore resources, never going above the maximum.
//   checkFailure- marks the mission as failed if Energy or Time reaches zero.

void applyCost(Player& p, int energy, int time);
void addEnergy(Player& p, int amount);
void addTime(Player& p, int amount);
void checkFailure(Player& p);



// --- util.h ---
// MODULE: Utilities (declarations) - small helper functions used everywhere.
//   hasItem / addItem / showInventory - manage the player's inventory list.
//   roomName - converts a (floor, room) pair into its readable name,
//              e.g. floor 5, room 2 -> "Train Boarding Platform".
#include <string>
bool hasItem(const struct Player& p, const string& item);
void addItem(struct Player& p, const string& item);
void showInventory(const struct Player& p);
string roomName(int floor, int room);



// --- logger.h ---
// MODULE: Logger (declaration) - writes the final session report (result, score,
// remaining energy/time, and which objectives were completed) to a text file.

void writeGameSummaryReport(const Player& p, const char* path);



// --- simulator.h ---
// MODULE: Simulator (declarations) - the main game engine.
//   runGame    - the main loop: shows the prompt, reads a command, and calls the
//                matching handler until the player wins, fails, or quits.
//   showStatus - prints the current location, Energy, Time and Score.

void runGame(Player& player);
void showStatus(const Player& player);



// --- switches.h ---
// MODULE: Command handlers (declarations) - one function for each action the
// player can type: move between rooms, inspect a room, collect an item, and
// use an item/object. The name "switches" comes from the room-specific
// decision logic (which room allows which action).

void handleMoveCommand(Player& p);
void handleInspectCommand(Player& p);
void handleCollectCommand(Player& p);
void handleUseCommand(Player& p);



// --- viewer_iface.h ---
// MODULE: Viewer interface (declarations) - the text shown to the player when
// the game starts: the welcome banner and the list of available commands.
void showWelcome();
void showHelp();



// ===== IMPLEMENTATIONS =====


// --- src/core/level.cpp ---
// MODULE IMPLEMENTATION: Level / building map.
// loadBuildingMap opens data/building.txt and copies it line by line into the
// array mapLines (up to 30 lines). It returns false if the file is missing or
// empty, so main() can warn the player without stopping the game.
// showBuildingMap prints those stored lines when the player types "map".

#include <fstream>
#include <iostream>
#include <string>

static string mapLines[30];
static int lineCount = 0;

bool loadBuildingMap(const string& path) {
    ifstream in(path);
    if (!in) return false;
    lineCount = 0;
    while (lineCount < 30 && getline(in, mapLines[lineCount])) ++lineCount;
    return lineCount > 0;
}
bool validateStartingRoom(int floor, int room) {
    return floor >= 1 && floor <= 5 && room >= 1 && room <= 4;
}
void showBuildingMap() {
    if (lineCount == 0) { cout << "Map not loaded.\n"; return; }
    for (int i = 0; i < lineCount; ++i) cout << mapLines[i] << '\n';
}



// --- src/core/physics.cpp ---
// MODULE IMPLEMENTATION: Resource rules.
// Energy and Time are clamped between 0 and their maximum using max()/min(), so
// they can never go negative or exceed the limit. Every action calls applyCost,
// which also runs checkFailure; if either resource hits 0 the mission is lost.

#include <algorithm>
void applyCost(Player& p, int energy, int time) {
    p.energy = max(0, p.energy - energy);
    p.time = max(0, p.time - time);
    checkFailure(p);
}
void addEnergy(Player& p, int amount) { p.energy = min(MAX_ENERGY, p.energy + amount); }
void addTime(Player& p, int amount) { p.time = min(MAX_TIME, p.time + amount); }
void checkFailure(Player& p) {
    if (p.energy <= 0 || p.time <= 0) p.missionFailed = true;
}



// --- src/core/util.cpp ---
// MODULE IMPLEMENTATION: Utility helpers.
// The inventory is a fixed array of up to MAX_INVENTORY names (31 characters
// each). addItem copies a name safely into the next free slot, hasItem searches
// the list, and showInventory prints it. roomName looks up the room's title in
// a 5 x 4 table (one row per floor, one column per room).


#include <iostream>
#include <cstring>
bool hasItem(const Player& p, const string& item) {
    for (int i = 0; i < p.inventoryCount; ++i) if (item == p.inventory[i]) return true;
    return false;
}
void addItem(Player& p, const string& item) {
    if (p.inventoryCount >= MAX_INVENTORY) return;
    strncpy(p.inventory[p.inventoryCount], item.c_str(), 31);
    p.inventory[p.inventoryCount][31] = '\0';
    ++p.inventoryCount;
}
void showInventory(const Player& p) {
    cout << "Inventory: ";
    if (!p.inventoryCount) cout << "(empty)";
    for (int i = 0; i < p.inventoryCount; ++i) cout << p.inventory[i] << (i+1<p.inventoryCount ? ", " : "");
    cout << '\n';
}
string roomName(int f, int r) {
    static const char* names[5][4] = {
        {"Entrance Lobby","Reception","Waiting Area","Utility Room"},
        {"Lounge","Archive","Lab","Meeting Room"},
        {"Stairwell Annex","Security Vestibule","Animal Room","Control Room"},
        {"First Aid Station","Medical Room","Maintenance Corridor","Office"},
        {"Security Room","Train Boarding Platform","Storage Room","Observation Deck"}
    };
    if (f < 1 || f > 5 || r < 1 || r > 4) return "Unknown";
    return names[f-1][r-1];
}



// --- src/core/logger.cpp ---
// MODULE IMPLEMENTATION: Final report.
// writeGameSummaryReport creates (or overwrites) out/game_summary.txt with the
// outcome (victory or defeat), final score, energy, time, last room and the
// status of each objective (1 = done, 0 = not done).

#include <fstream>
void writeGameSummaryReport(const Player& p, const char* path) {
    ofstream out(path);
    if (!out) return;
    out << "THE LAST TRAIN - FINAL SESSION REPORT\n";
    out << "Result: " << (p.missionWon ? "VICTORY" : "DEFEAT / INCOMPLETE") << "\n";
    out << "Final score: " << p.score << "\nEnergy: " << p.energy << "\nTime: " << p.time << "\n";
    out << "Room: F" << p.floor << "-R" << p.room << "\n";
    out << "Master Key: " << p.masterKey << "\nClues 4,2,7: " << p.clue4 << "," << p.clue2 << "," << p.clue7 << "\n";
    out << "Cabinet unlocked: " << p.cabinetUnlocked << "\nTrain Key: " << p.trainKey << "\n";
    out << "Passenger rescued: " << p.passengerRescued << "\nCat rescued: " << p.catRescued << "\n";
    out << "Fuse installed: " << p.fuseInstalled << "\nLift Pass: " << p.liftPass << "\nTrain boarded: " << p.trainBoarded << "\n";
}



// --- src/core/viewer_iface_core.cpp ---
// MODULE IMPLEMENTATION: Screen text.
// showWelcome prints the title banner and the mission goal. showHelp prints
// every command the player can type. Keeping all of this display text in one
// module means the game logic itself stays free of presentation details.

#include <iostream>
void showWelcome() {
    cout << "\n=====================================\n";
    cout << "          THE LAST TRAIN\n";
    cout << "=====================================\n";
    cout << "Rescue the passenger and cat, find the Train Key, and board the train.\n";
}
void showHelp() {
    cout << "Commands: move, inspect, collect, use, status, inventory, map, save, load, help, quit\n";
}



// --- src/core/simulator.cpp ---
// MODULE IMPLEMENTATION: Game engine, saving and loading.
// saveGameStateToFile writes the Player data as plain numbers (1/0 for flags)
// to out/savegame.txt: line 1 = location/energy/time/score/trips, lines 2-5 =
// the true/false flags, then the inventory count and one item name per line.
// loadGameStateFromFile reads the same layout back in the same order and
// rejects the file if it is missing or corrupted.
// runGame is the main loop that reads commands and calls the right handler.







#include <iostream>
#include <fstream>
#include <string>

static void saveGameStateToFile(const Player& p, const char* path) {
    ofstream o(path);
    if (!o) { cout << "Could not save game.\n"; return; }
    o << p.floor << ' ' << p.room << ' ' << p.energy << ' ' << p.time << ' ' << p.score << ' ' << p.emergencyTrips << '\n';
    o << p.masterKey << ' ' << p.clue4 << ' ' << p.clue2 << ' ' << p.clue7 << ' ' << p.cabinetUnlocked << ' ' << p.trainKey << '\n';
    o << p.catCarrier << ' ' << p.catRescued << ' ' << p.medicalKit << ' ' << p.passengerRescued << '\n';
    o << p.fuse << ' ' << p.fuseInstalled << ' ' << p.liftPass << ' ' << p.lift2Active << '\n';
    o << p.energyPack1 << ' ' << p.energyPack2 << ' ' << p.toolkit << ' ' << p.observationToken << '\n';
    o << p.inventoryCount << '\n';
    for (int i=0;i<p.inventoryCount;++i) o << p.inventory[i] << '\n';
    cout << "Game saved to out/savegame.txt\n";
}
static bool loadGameStateFromFile(Player& p, const char* path) {
    ifstream in(path);
    if (!in) return false;
    in >> p.floor >> p.room >> p.energy >> p.time >> p.score >> p.emergencyTrips;
    in >> p.masterKey >> p.clue4 >> p.clue2 >> p.clue7 >> p.cabinetUnlocked >> p.trainKey;
    in >> p.catCarrier >> p.catRescued >> p.medicalKit >> p.passengerRescued;
    in >> p.fuse >> p.fuseInstalled >> p.liftPass >> p.lift2Active;
    in >> p.energyPack1 >> p.energyPack2 >> p.toolkit >> p.observationToken;
    in >> p.inventoryCount; in.ignore(10000,'\n');
    if (!in || p.inventoryCount < 0 || p.inventoryCount > MAX_INVENTORY) return false;
    for (int i=0;i<p.inventoryCount;++i) in.getline(p.inventory[i],32);
    return static_cast<bool>(in);
}
void showStatus(const Player& p) {
    cout << "\nLocation: F" << p.floor << "-R" << p.room << " (" << roomName(p.floor,p.room) << ")"
              << "\nEnergy: " << p.energy << " | Time: " << p.time << " | Score: " << p.score << "\n";
}
void runGame(Player& p) {
    showWelcome(); showHelp();
    string command;
    while (!p.missionFailed && !p.missionWon) {
        showStatus(p);
        cout << "\nCommand> ";
        if (!(cin >> command)) break;
        if (command=="move") handleMoveCommand(p);
        else if (command=="inspect") handleInspectCommand(p);
        else if (command=="collect") handleCollectCommand(p);
        else if (command=="use") handleUseCommand(p);
        else if (command=="status") showStatus(p);
        else if (command=="inventory") showInventory(p);
        else if (command=="map") showBuildingMap();
        else if (command=="save") saveGameStateToFile(p,"out/savegame.txt");
        else if (command=="load") {
            if (loadGameStateFromFile(p,"out/savegame.txt")) cout << "Game loaded.\n";
            else cout << "No valid save file found.\n";
        }
        else if (command=="help") showHelp();
        else if (command=="quit") break;
        else cout << "Unknown command. Type help.\n";
        if (p.missionFailed) cout << "Mission failed: Energy or Time reached zero.\n";
        if (p.missionWon) cout << "MISSION COMPLETE! You boarded the last train.\n";
    }
    writeGameSummaryReport(p,"out/game_summary.txt");
}



// --- src/core/switches.cpp ---
// MODULE IMPLEMENTATION: Player actions.
// handleMoveCommand checks which rooms are connected (doors, windows, the
// locked door, staircases, Lift 1 and Lift 2) and charges Energy/Time
// depending on the route type: lift costs most, window next, door/stairs least.
// handleInspectCommand reveals clues (digits 4, 2, 7) and the Fuse.
// handleCollectCommand picks up items and rescues in specific rooms.
// handleUseCommand opens the cabinet with code 427, installs the Fuse, and
// boards the train once every requirement is met.



#include <iostream>
#include <string>

static bool at(const Player& p,int f,int r){ return p.floor==f && p.room==r; }
void handleMoveCommand(Player& p) {
    cout << "Destination floor (1-5): "; int f; cin >> f;
    cout << "Destination room (1-4): "; int r; cin >> r;
    if (f<1 || f>5 || r<1 || r>4) {
        cout << "Invalid room. No resources consumed.\n"; return;
    }
    const int of=p.floor, oldRoom=p.room;
    bool ok=false, window=false, lift=false;
    // Ordinary doors.
    if (of==f && (
        (of==1 && ((oldRoom==3&&r==4)||(oldRoom==4&&r==3))) ||
        (of==2 && ((oldRoom==1&&r==2)||(oldRoom==2&&r==1)||(oldRoom==3&&r==4)||(oldRoom==4&&r==3))) ||
        (of==3 && ((oldRoom==3&&r==4)||(oldRoom==4&&r==3))) ||
        (of==4 && ((oldRoom==3&&r==4)||(oldRoom==4&&r==3))) ||
        (of==5 && ((oldRoom==1&&r==2)||(oldRoom==2&&r==1)||(oldRoom==2&&r==3)||(oldRoom==3&&r==2)))
    )) ok=true;
    // Windows.
    if (of==f && (
        (of==1 && ((oldRoom==1&&r==2)||(oldRoom==2&&r==1))) ||
        (of==3 && ((oldRoom==2&&r==3)||(oldRoom==3&&r==2))) ||
        (of==4 && ((oldRoom==1&&r==2)||(oldRoom==2&&r==1))) ||
        (of==5 && ((oldRoom==3&&r==4)||(oldRoom==4&&r==3)))
    )) { ok=true; window=true; }
    // Locked door F3-R1 <-> F3-R2.
    if (of==3 && f==3 && ((oldRoom==1&&r==2)||(oldRoom==2&&r==1))) {
        if (!p.masterKey) { cout<<"Locked door: Master Key required.\n"; return; }
        ok=true;
    }
    // Staircases.
    if ((of==1&&oldRoom==1&&f==2&&r==1)||(of==2&&oldRoom==1&&f==1&&r==1)||
        (of==2&&oldRoom==1&&f==3&&r==1)||(of==3&&oldRoom==1&&f==2&&r==1)||
        (of==4&&oldRoom==1&&f==5&&r==1)||(of==5&&oldRoom==1&&f==4&&r==1)) ok=true;
    // Lift 1.
    if ((of==1&&(oldRoom==2||oldRoom==3)&&f==2&&(r==2||r==3)) ||
        (of==2&&(oldRoom==2||oldRoom==3)&&f==1&&(r==2||r==3))) { ok=true; lift=true; }
    // Lift 2.
    if ((of==2&&oldRoom==4&&f==4&&r==4)||(of==4&&oldRoom==4&&f==5&&r==4)||
        (of==5&&oldRoom==4&&f==4&&r==4)||(of==4&&oldRoom==4&&f==2&&r==4)||
        (of==2&&oldRoom==4&&f==5&&r==4)||(of==5&&oldRoom==4&&f==2&&r==4)) {
        if (p.lift2Active && p.liftPass) { ok=true; lift=true; }
        else if (p.emergencyTrips>0) { ok=true; lift=true; --p.emergencyTrips; }
        else { cout<<"Lift 2 unavailable: install Fuse and obtain Lift Pass.\n"; return; }
    }
    if (!ok) { cout<<"No direct connection between those rooms.\n"; return; }
    p.floor=f; p.room=r;
    if (lift) applyCost(p,4,3);
    else if (window) applyCost(p,3,2);
    else applyCost(p,2,1);
    cout<<"Moved successfully.\n";
}
void handleInspectCommand(Player& p) {
    applyCost(p,1,1);
    cout<<"You inspect "<<roomName(p.floor,p.room)<<". ";
    if(at(p,3,2)){p.clue4=true;cout<<"You discover clue digit 4 and a Fuse. "; if(!p.fuse){p.fuse=true;addItem(p,"Fuse");}}
    else if(at(p,4,3)){p.clue2=true;cout<<"You discover clue digit 2. ";}
    else if(at(p,5,1)){p.clue7=true;cout<<"You discover clue digit 7. ";}
    else cout<<"Nothing new is found. ";
    cout<<"\n";
}
void handleCollectCommand(Player& p) {
    if(at(p,1,2)&&!p.masterKey){p.masterKey=true;p.score+=10;addItem(p,"Master Key");applyCost(p,1,1);cout<<"Master Key collected.\n";}
    else if(at(p,1,4)&&!p.energyPack1){p.energyPack1=true;addEnergy(p,25);applyCost(p,0,0);cout<<"Energy Pack collected (+25).\n";}
    else if(at(p,1,4)&&p.energyPack1&&!p.energyPack2){p.energyPack2=true;addEnergy(p,25);cout<<"Second Energy Pack collected (+25).\n";}
    else if(at(p,2,3)&&!p.toolkit){p.toolkit=true;addEnergy(p,15);addItem(p,"Emergency Toolkit");cout<<"Toolkit collected (+15 Energy).\n";}
    else if(at(p,3,3)&&p.catCarrier&&!p.catRescued){p.catRescued=true;p.score+=100;applyCost(p,1,1);cout<<"Cat secured! +100 points.\n";}
    else if(at(p,4,2)&&!p.medicalKit){p.medicalKit=true;addItem(p,"Medical Kit");applyCost(p,1,1);cout<<"Medical Kit collected.\n";}
    else if(at(p,4,2)&&p.medicalKit){addItem(p,"Emergency Access Card");cout<<"Emergency Access Card collected (3 trips).\n";}
    else if(at(p,4,1)&&p.medicalKit&&!p.passengerRescued){p.passengerRescued=true;p.score+=100;applyCost(p,1,1);cout<<"Passenger rescued! +100 points.\n";}
    else if(at(p,5,3)&&!p.catCarrier){p.catCarrier=true;addItem(p,"Cat Carrier");applyCost(p,1,1);cout<<"Cat Carrier collected.\n";}
    else if(at(p,3,4)&&!p.liftPass){p.liftPass=true;addItem(p,"Lift Pass");p.score+=20;applyCost(p,1,1);cout<<"Lift Pass collected.\n";}
    else if(at(p,5,4)&&!p.observationToken){p.observationToken=true;addTime(p,15);cout<<"Observation Token collected (+15 Time).\n";}
    else cout<<"No available item here, or prerequisite not met.\n";
}
void handleUseCommand(Player& p) {
    if(at(p,5,1)&&p.clue4&&p.clue2&&p.clue7&&!p.cabinetUnlocked){
        cout<<"Enter cabinet code: ";int code;cin>>code;
        if(code==427){p.cabinetUnlocked=true;p.trainKey=true;p.score+=50;addItem(p,"Train Key");cout<<"Cabinet unlocked. Train Key acquired.\n";}
        else cout<<"Incorrect code.\n";
    } else if(at(p,3,4)&&p.fuse&&!p.fuseInstalled){
        p.fuseInstalled=true;p.lift2Active=true;p.score+=20;applyCost(p,1,1);cout<<"Fuse installed. Lift 2 activated.\n";
    } else if(at(p,5,2)&&p.trainKey&&p.catRescued&&p.passengerRescued){
        p.trainBoarded=true;p.missionWon=true;p.score+=200;cout<<"Train prepared and boarded.\n";
    } else cout<<"Nothing can be used here, or required items/objectives are missing.\n";
}



// --- src/core/main_core.cpp ---
// MODULE IMPLEMENTATION: Program entry point.
// main creates the Player, validates the starting room, tries to load the map
// from data/building.txt (the game still runs if it is missing), and then
// hands control to runGame. Run the program from the project folder so the
// relative paths "data/" and "out/" are found.



#include <iostream>
int main() {
    Player player;
    if (!validateStartingRoom(player.floor,player.room)) {
        cerr << "Invalid starting room.\n"; return 1;
    }
    if (!loadBuildingMap("data/building.txt"))
        cerr << "Warning: map file could not be loaded; game can still run.\n";
    runGame(player);
    return 0;
}

