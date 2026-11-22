#include "stdafx.h"
#include "MA/MA_Classes.h"
#include "TRAOD/RMX/RMX_Functions.h"


/*------------------------------------------------------------------------------------------------------------------
Lit Rooms dell'acqua (vedi Isolate_duplicated_lights): un'acqua nella lista di piu' stanze e' ripetuta (stesso hash e box).
Nodi di un'acqua: <nome>_BOX (dati, rmxType 7), _waterpatch. La _BOX principale (centro nel box della
propria stanza) riceve waterRoomsAuto = "0" e waterRooms (come litRooms delle luci), le _BOX delle copie waterCopyOf; la superficie (_waterpatch) delle
copie va nel layer <LIVELLO>_duplicated_water, nascosto.
------------------------------------------------------------------------------------------------------------------*/
unsigned int Isolate_duplicated_water (MA_EXPORT &MA)
{
	unsigned int nDuplicatedWater = 0;
	string duplicated = AOD_IO.levelname + "_duplicated_water";
	auto IsWater = [&](const Mesh &m)
	{
		if (m.name.size() < 4 || m.name.compare(m.name.size() - 4, 4, "_BOX") != 0 || m.X.empty())
			return false;
		for (const pair <string, int> &a : m.int_attributes)
			if (a.first == "rmxType")
				return a.second == 7;
		return false;
	};
	auto Box = [](const Mesh &m, float *mn, float *mx)
	{
		const vector <float> *v[3] = {&m.X, &m.Y, &m.Z};
		for (int k = 0; k < 3; k++)
		{
			mn[k] = *min_element(v[k]->begin(), v[k]->end());
			mx[k] = *max_element(v[k]->begin(), v[k]->end());
		}
	};
	vector <bool> done(MA.Mesh.size(), false);
	for (size_t b = 0; b < MA.Mesh.size(); b++)
	{
		if (done[b] || !IsWater(MA.Mesh[b]))
			continue;
		string hash = RMX_StringAttribute(MA.Mesh[b].string_attributes, "nodeHash");
		float bmin[3], bmax[3];
		Box(MA.Mesh[b], bmin, bmax);
		vector <size_t> group;
		vector <string> parents;
		vector <float> centers;
		for (size_t i = b; i < MA.Mesh.size(); i++)
		{
			if (done[i] || !IsWater(MA.Mesh[i]) || RMX_StringAttribute(MA.Mesh[i].string_attributes, "nodeHash") != hash)
				continue;
			float mn[3], mx[3];
			Box(MA.Mesh[i], mn, mx);
			if (!equal(mn, mn + 3, bmin) || !equal(mx, mx + 3, bmax))
				continue;
			group.push_back(i);
			done[i] = true;
			parents.push_back(MA.Mesh[i].parent);
			for (int k = 0; k < 3; k++)
				centers.push_back(0.5f * (mn[k] + mx[k]));
		}
		string rooms;
		size_t primary = group[RMX_LitPrimary(parents, centers, rooms)];
		MA.Mesh[primary].string_attributes.push_back(make_pair(string("waterRoomsAuto"), string("0")));
		MA.Mesh[primary].string_attributes.push_back(make_pair(string("waterRooms"), rooms));
		for (size_t i : group)
		{
			if (i == primary)
				continue;
			MA.Mesh[i].string_attributes.push_back(make_pair(string("waterCopyOf"), MA.Mesh[primary].name));
			string patch = MA.Mesh[i].name.substr(0, MA.Mesh[i].name.size() - 4) + "_waterpatch";
			for (PolyPlane &p : MA.PolyPlane)
				if (p.name == patch)
					p.layer = duplicated;
			for (BossWave &w : MA.BossWave)
				if (w.name == patch)
					w.layer = duplicated;
			nDuplicatedWater++;
		}
	}

	if (nDuplicatedWater > 0)						// Aggiunta layer per l'acqua ridondante
	{
		Layer templayer;
		templayer.name = duplicated;
		templayer.Label_ARGB = 0x207B7BFF;
		templayer.Visible = false;
		MA.Layer.push_back(templayer);
	}

	return nDuplicatedWater;
}
