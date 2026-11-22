#include "stdafx.h"
#include "MA/MA_Classes.h"
#include "TRAOD/RMX/RMX_Functions.h"


vector <RMX_ROOM_BOX> RMX_RoomBoxes;


/*------------------------------------------------------------------------------------------------------------------
Lit Rooms (level editor). Il gioco illumina personaggi e oggetti animati con le luci della stanza che contiene il loro
punto (mapSetLights: mapGetRoomFromPoint, poi solo la lista luci di quella stanza, le 3 piu' vicine entro il raggio
esterno): una luce che raggiunge piu' stanze e' ripetuta nella lista di ognuna (stessa luce = stesso hash e posizione).
Per ogni gruppo di copie la principale (quella il cui punto e' nel box della propria stanza, altrimenti la piu' vicina)
riceve litRoomsAuto = "0" (lista manuale) e litRooms (indici delle stanze del gruppo, la sua compresa); le altre litCopyOf
= nome della principale e il layer <LIVELLO>_duplicated_lights, nascosto (in Arnold renderebbero la scena troppo
luminosa). L'editor mostra solo la principale e riscrive le copie secondo litRooms.
------------------------------------------------------------------------------------------------------------------*/
unsigned int RMX_LitPrimary (const vector <string> &parents, const vector <float> &centers, string &rooms)
{
	unsigned int primary = 0;
	float best = 1e30f;
	vector <unsigned int> list;
	for (size_t i = 0; i < parents.size(); i++)
	{
		const RMX_ROOM_BOX *room = nullptr;
		for (const RMX_ROOM_BOX &r : RMX_RoomBoxes)
			if (r.name == parents[i])
				room = &r;
		if (!room)
			continue;
		list.push_back(room->index);
		float d = room->flip ? 1.0f : 0.0f;										// A parita' una stanza non flip
		for (int k = 0; k < 3; k++)
		{
			float c = centers[3 * i + k], g = max(max(room->bmin[k] - c, 0.0f), c - room->bmax[k]);
			d += g * g;
		}
		if (d < best)
		{
			best = d;
			primary = (unsigned int)i;
		}
	}
	sort(list.begin(), list.end());
	list.erase(unique(list.begin(), list.end()), list.end());
	rooms.clear();
	for (unsigned int r : list)
		rooms += (rooms.empty() ? "" : " ") + to_string(r);
	return primary;
}


string RMX_StringAttribute (const vector <pair <string, string>> &attributes, const string &name)
{
	for (const pair <string, string> &a : attributes)
		if (a.first == name)
			return a.second;
	return "";
}


unsigned int Isolate_duplicated_lights (MA_EXPORT &MA)
{
	unsigned int nDuplicatedLights = 0;
	string duplicated = AOD_IO.levelname + "_duplicated_lights";
	vector <bool> done(MA.Light.size(), false);
	for (size_t l = 0; l < MA.Light.size(); l++)
	{
		if (done[l])
			continue;
		string hash = RMX_StringAttribute(MA.Light[l].string_attributes, "nodeHash");
		vector <size_t> group;
		for (size_t i = l; i < MA.Light.size(); i++)
			if (!done[i] && RMX_StringAttribute(MA.Light[i].string_attributes, "nodeHash") == hash && MA.Light[i].tX == MA.Light[l].tX &&
				MA.Light[i].tY == MA.Light[l].tY && MA.Light[i].tZ == MA.Light[l].tZ)
			{
				group.push_back(i);
				done[i] = true;
			}
		vector <string> parents;
		vector <float> centers;
		for (size_t i : group)
		{
			parents.push_back(MA.Light[i].parent);
			centers.insert(centers.end(), {MA.Light[i].tX, MA.Light[i].tY, MA.Light[i].tZ});
		}
		string rooms;
		size_t primary = group[RMX_LitPrimary(parents, centers, rooms)];
		MA.Light[primary].string_attributes.push_back(make_pair(string("litRoomsAuto"), string("0")));
		MA.Light[primary].string_attributes.push_back(make_pair(string("litRooms"), rooms));
		for (size_t i : group)
			if (i != primary)
			{
				MA.Light[i].layer = duplicated;
				MA.Light[i].string_attributes.push_back(make_pair(string("litCopyOf"), MA.Light[primary].name));
				nDuplicatedLights++;
			}
	}

	if (nDuplicatedLights > 0)						// Aggiunta layer per luci ridondanti
	{
		Layer templayer;
		templayer.name = duplicated;
		templayer.Label_ARGB = 0xFF999900;
		templayer.Visible = false;
		MA.Layer.push_back(templayer);
	}

	return nDuplicatedLights;
}
