#pragma once
#include <map>
#include <set>
#include "FBX/FBX_Classes.h"
#include "MA/MA_Classes.h"


bool Export_RMX (string filename);

bool RMX_Read (string filename, FBX_EXPORT &FBX, MA_EXPORT &MA);

string Reverb_preset (unsigned int ReverbID);

void RMX_Light (ifstream &rmxfile, string name, string room_name, string layer, ofstream &out, FBX_EXPORT &FBX, MA_EXPORT &MA);

void RMX_Water (ifstream &rmxfile, string name, string room_name, string layer, ofstream &out, FBX_EXPORT &FBX, MA_EXPORT &MA);


void RMX_Audio_Locator (ifstream &rmxfile, string name, string room_name, string layer, ofstream &out, FBX_EXPORT &FBX, MA_EXPORT &MA);

void RMX_Portal (ifstream &rmxfile, string name, string room_name, string layer, ofstream &out, FBX_EXPORT &FBX, MA_EXPORT &MA, set <string> &used_names);

struct RMX_MSG;

string RMX_HashLabel (uint32_t hash);						// "nome (0x<hash>)" se il nome e' noto, altrimenti "0x<hash>": letto in modo esatto da LEVELBUILD

string RMX_Floats (const float *values, int count);			// Valori esatti separati da spazi (MA_Float)

template <class T> void RMX_NodeAttributes (T &node, uint32_t type, uint32_t hash)	// Attributi comuni dei nodi RMX: rmxType e nodeHash
{
	node.int_attributes.push_back(make_pair(string("rmxType"), (int)type));
	node.string_attributes.push_back(make_pair(string("nodeHash"), RMX_HashLabel(hash)));
}

void RMX_Object (ifstream &rmxfile, string name, string room_name, string layer, ofstream &out, FBX_EXPORT &FBX, MA_EXPORT &MA);

string RMX_NodeLabel (uint32_t hash);						// Nome originale o noto agli script dell'hash di un nodo, altrimenti 0x<hash>

string RMX_MessagesText (const vector <RMX_MSG> &messages, string separator);	// "NM_X => gruppo di eventi" per ogni RMX_MSG

uint32_t RMX_Emitter (ifstream &rmxfile, string name, string room_name, string layer, ofstream &out, FBX_EXPORT &FBX, MA_EXPORT &MA);

uint32_t RMX_Trigger (ifstream &rmxfile, string name, string room_name, unsigned int room, string layer, ofstream &out, stringstream &text, FBX_EXPORT &FBX, MA_EXPORT &MA);

class RMX_WaypointInfo {				// Dati di un waypoint necessari per costruire il grafo dopo aver letto tutte le stanze
public:
	uint32_t hash;						// Hash del nome del waypoint
	string name;						// Nome del locator esportato
	Vec3 pos;							// Posizione (coordinate del mondo)
	vector <uint32_t> links;			// Hash dei waypoint collegati
};

uint32_t RMX_Waypoint (ifstream &rmxfile, string room_name, string layer, ofstream &out, FBX_EXPORT &FBX, MA_EXPORT &MA, vector <RMX_WaypointInfo> &waypoints);

void RMX_Waypoint_Graph (const vector <RMX_WaypointInfo> &waypoints, string layer, MA_EXPORT &MA);

struct RMX_Actor {						// Record del database dei personaggi (ACTOR.DB)
	uint32_t ID;						// Identificativo (RMX_CHARLOC.ActorID)
	int Health;							// Salute iniziale (-1 = non uccidibile)
	uint32_t Type;						// 1 = player, 2 = neutral (non giocante / cutscene), 3 = enemy, 4 = obj
	uint32_t BaseID;					// ID del modello base
	const char *Name;					// Nome del personaggio
};

const RMX_Actor *RMX_GetActor (uint32_t id);

const RMX_Actor *RMX_GetActorByHash (uint32_t hash);

void RMX_AddActorNames (map <uint32_t, string> &names);

void RMX_Charloc (ifstream &rmxfile, string room_name, string layer, string pawn_layer, ofstream &out, FBX_EXPORT &FBX, MA_EXPORT &MA, map <string, unsigned int> &name_count);

struct RMX_ROOM_BOX {					// Box di una stanza letta da RMX_Read (Lit Rooms delle luci e dell'acqua)
	string name;						// Gruppo della stanza nella scena Maya
	unsigned int index;
	float bmin[3], bmax[3];
	bool flip;
};
extern vector <RMX_ROOM_BOX> RMX_RoomBoxes;

// Principale di un gruppo di copie (stessa luce / acqua nelle liste di piu' stanze): quella il cui centro e' nel box della
// propria stanza, altrimenti la piu' vicina (a parita' non flip). parents = gruppi delle stanze, centers = 3 float per copia,
// rooms = indici delle stanze del gruppo in ordine ("0 4 5")
unsigned int RMX_LitPrimary (const vector <string> &parents, const vector <float> &centers, string &rooms);

string RMX_StringAttribute (const vector <pair <string, string>> &attributes, const string &name);

// Luci / acqua ripetute in piu' stanze: litRoomsAuto "0" e litRooms sulla principale, litCopyOf e layer duplicated sulle copie
unsigned int Isolate_duplicated_lights (MA_EXPORT &MA);

unsigned int Isolate_duplicated_water (MA_EXPORT &MA);