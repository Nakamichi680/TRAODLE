#include "stdafx.h"
#include "Misc_Functions.h"
#include "AOD_Names.h"
#include "FBX/FBX_Classes.h"
#include "MA/MA_Classes.h"
#include "MA/MA_Functions.h"
#include "TRAOD/RMX/RMX_Struct.h"
#include "TRAOD/RMX/RMX_Functions.h"
#include "TRAOD/EVX/EVX_Functions.h"
#include "TRAOD/CSS/CSS_Functions.h"


/*------------------------------------------------------------------------------------------------------------------
Oggetto interattivo (RMX_OBJECT, nodo alla posizione corrente del file): locator nella stanza con posizione, rotazione e
scala del nodo e tutti i suoi dati come attributi (valori esatti per LEVELBUILD): objectSlot (slot della ZONE), objectIndex
(Object Template), objFlags, dbKey, nElements, script, messages (messaggi ricevuti -> gruppi di eventi) e l'illuminazione
(3 luci direzionali e luce ambientale). La geometria dell'oggetto e' nella scena della ZONE (gruppo _OBJECT_, se lo slot non
e' vuoto): questo locator e' il nodo del file RMX.
------------------------------------------------------------------------------------------------------------------*/
void RMX_Object (ifstream &rmxfile, string name, string room_name, string layer, ofstream &out, FBX_EXPORT &FBX, MA_EXPORT &MA)
{
	RMX_OBJECT o;
	rmxfile.read(reinterpret_cast<char*>(&o), sizeof(o));
	vector <RMX_MSG> messages(min(o.nMessages, 100u));
	if (!messages.empty())
		rmxfile.read(reinterpret_cast<char*>(messages.data()), messages.size() * sizeof(RMX_MSG));
	if (!rmxfile)
	{
		msg(msg::TGT::FILE_CONS, msg::TYP::WARN) << "Error reading object " << name << ".";
		rmxfile.clear();
		return;
	}
	Locator loc;
	loc.name = name;
	loc.parent = room_name;
	loc.FBX_parent = hashID(room_name, "Group");
	loc.layer = layer;
	loc.translate_flag = loc.rotate_flag = loc.scale_flag = true;
	loc.tX = o.Node.Xpos;	loc.tY = o.Node.Ypos;	loc.tZ = o.Node.Zpos;
	loc.rX = o.Node.Xrot;	loc.rY = o.Node.Yrot;	loc.rZ = o.Node.Zrot;
	loc.sX = o.Node.Xscal;	loc.sY = o.Node.Yscal;	loc.sZ = o.Node.Zscal;
	RMX_NodeAttributes(loc, 0, o.Node.Hash);
	loc.int_attributes.push_back(make_pair(string("objectSlot"), (int)o.ZoneSlot));
	loc.int_attributes.push_back(make_pair(string("objectIndex"), (int)o.ObjectIndex));
	string template_name = AOD_TemplateName(o.ObjectIndex, EVX_GetTemplates().size());
	if (!template_name.empty())
		loc.string_attributes.push_back(make_pair(string("objectTemplate"), template_name));
	loc.int_attributes.push_back(make_pair(string("objFlags"), (int)o.ObjFlags));
	loc.int_attributes.push_back(make_pair(string("dbKey"), (int)o.absDBKey));
	loc.int_attributes.push_back(make_pair(string("nElements"), (int)o.nElements));
	{
		string flags_text;													// Bit noti dal codice del gioco (spostati qui dai gruppi della zona: l'oggetto e' il nodo RMX)
		const pair <uint32_t, const char*> known[] = {{0x10, "ROCKING"}, {0x10000, "NOPHYSICS"}, {0x20000, "OPENABLE"}, {0x40000, "OPEN"}, {0x1000000, "SWITCHON"}};
		for (const pair <uint32_t, const char*> &k : known)
			if (o.ObjFlags & k.first)
				flags_text += (flags_text.empty() ? "" : " ") + string(k.second);
		if (!flags_text.empty())
			loc.string_attributes.push_back(make_pair(string("objFlagsText"), flags_text));
		string cutscenes = CS_CutscenesHidingNode(o.Node.Hash);				// Filmati che nascondono l'oggetto (#MAP WORLD OFF)
		if (!cutscenes.empty())
			loc.string_attributes.push_back(make_pair(string("cutsceneOff"), cutscenes));
	}
	if (o.LinkedHash != 0)
		loc.string_attributes.push_back(make_pair(string("script"), RMX_HashLabel(o.LinkedHash)));
	if (!messages.empty())
		loc.string_attributes.push_back(make_pair(string("messages"), RMX_MessagesText(messages, "; ")));
	loc.string_attributes.push_back(make_pair(string("lightDirections"), RMX_Floats(o.Light1_dir, 4) + "; " + RMX_Floats(o.Light2_dir, 4) + "; " + RMX_Floats(o.Light3_dir, 4)));
	loc.string_attributes.push_back(make_pair(string("lightColors"), RMX_Floats(o.Light1_RGBA, 4) + "; " + RMX_Floats(o.Light2_RGBA, 4) + "; " + RMX_Floats(o.Light3_RGBA, 4)));
	char ambient[64];
	snprintf(ambient, sizeof(ambient), "0x%08X 0x%08X 0x%08X 0x%08X", o.Ambient_RGBA[0], o.Ambient_RGBA[1], o.Ambient_RGBA[2], o.Ambient_RGBA[3]);
	loc.string_attributes.push_back(make_pair(string("ambient"), string(ambient)));	// Float "biased" 0x4B0000nn
	FBX.Locator.push_back(loc);
	MA.Locator.push_back(loc);
	out << "	Name: " << name << endl;
	out << "	Hashed name: " << RMX_HashLabel(o.Node.Hash) << endl;
	out << "	Slot: " << o.ZoneSlot << ", template: " << o.ObjectIndex << ", flags: 0x" << hex << o.ObjFlags << dec << ", messages: " << messages.size() << endl;
}
