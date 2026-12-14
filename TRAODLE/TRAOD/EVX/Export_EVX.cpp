#include "stdafx.h"
#include "Classes.h"
#include "TRAOD/SCX/SCX_Functions.h"
#include "TRAOD/EVX/EVX_Functions.h"
#include "TRAOD/EVX/EVX_Messages.h"
#include "TRAOD/CAL/CAL_Functions.h"
#include "MA/MA_Functions.h"
#include "AOD_Names.h"
#include "TRAOD/RMX/RMX_Struct.h"
#include "TRAOD/RMX/RMX_Functions.h"
#include <cstddef>


// Code dei messaggi dei nodi (RMX_MSG): contatore e inizio della coda per tipo di nodo [LOG]
static_assert(offsetof(RMX_OBJECT, nMessages) == 372, "RMX_OBJECT.nMessages");
static_assert(offsetof(RMX_TRIGGER, nActions) == 388 && offsetof(RMX_TRIGGER, nConditions) == 404, "RMX_TRIGGER");
static_assert(offsetof(RMX_WATER, nMessages) == 416, "RMX_WATER.nMessages");
static_assert(offsetof(RMX_EMITTER, nMessages) == 408, "RMX_EMITTER.nMessages");


class EVX_Binding {							// Nodo che avvia un gruppo di eventi quando riceve un messaggio (RMX_MSG)
public:
	uint32_t node;							// Hash del nodo
	uint32_t message;						// Messaggio NM_* ricevuto
};




string EVX_MessageName (uint32_t id)
{
	return id < EVX_nMessages ? string(EVX_Messages[id].name) : "MESSAGE_" + to_string(id);
}


/*------------------------------------------------------------------------------------------------------------------
Indice dei nodi della mappa (file <LIVELLO>.RMX, vedi RMX_Struct.h): per ogni hash il tipo di nodo, la stanza e la
posizione, per descrivere i destinatari dei messaggi (i nomi dei nodi non sono salvati nei file del gioco).
In bindings vengono raccolti, per indice del gruppo di eventi, i nodi che lo avviano: code RMX_MSG (messaggio ricevuto,
indice del gruppo) di oggetti, trigger (dopo le azioni), volumi d'acqua (16 bytes per messaggio) ed emitter.
------------------------------------------------------------------------------------------------------------------*/
static map <uint32_t, string> EVX_ReadNodeIndex (map <uint32_t, vector <EVX_Binding>> &bindings)
{
	static const char *types[] = {"OBJECT", "LIGHT", "CHARLOC", "TRIGGER", "PORTAL", "WAYPOINT", "ACTOR", "WATER", "EMITTER",
								  "CAMERA", "PS2_ROOM_OBJ", "AUDIO_LOCATOR", "ROOM"};
	map <uint32_t, string> index;
	ifstream rmxfile(AOD_IO.levelname + ".RMX", std::ios::binary);
	vector <uint8_t> data((istreambuf_iterator<char>(rmxfile)), istreambuf_iterator<char>());
	RMX_HEADER header;
	if (data.size() < sizeof(header))
		return index;
	memcpy(&header, data.data(), sizeof(header));
	for (uint32_t r = 0; r < header.nRooms && sizeof(RMX_HEADER) + 4 * (r + 1) <= data.size(); r++)
	{
		uint32_t room_offset;
		memcpy(&room_offset, &data[sizeof(RMX_HEADER) + 4 * r], 4);
		RMX_ROOM room;
		if ((size_t)room_offset + sizeof(room) > data.size())
			continue;
		memcpy(&room, &data[room_offset], sizeof(room));
		stringstream room_text;
		room_text << "ROOM " << r;
		index[room.Room_ID] = room_text.str();
		const uint32_t *lists = &room.NL_OBJ_First;					// Coppie (primo, ultimo) per tipo di nodo
		for (uint32_t t = 0; t < 12; t++)
		{
			uint32_t node = lists[2 * t];
			for (unsigned int guard = 0; node && guard < 100000; guard++)
			{
				RMX_NODE_HEADER h;
				if ((size_t)room_offset + node + sizeof(h) > data.size())
					break;
				memcpy(&h, &data[room_offset + node], sizeof(h));
				stringstream text;
				text << (h.Type < 13 ? types[h.Type] : "NODE") << ", room " << r << ", pos " << fixed << setprecision(0) << h.Xpos << " " << h.Ypos << " " << h.Zpos;
				if (h.Type == 2 && (size_t)room_offset + node + sizeof(RMX_CHARLOC) <= data.size())	// Personaggio (ACTOR.DB)
				{
					RMX_CHARLOC charloc;
					memcpy(&charloc, &data[room_offset + node], sizeof(charloc));
					const RMX_Actor *actor = RMX_GetActor(charloc.ActorID);
					if (actor)
						text << ", " << actor->Name;
				}
				if (!index.count(h.Hash))
					index[h.Hash] = text.str();
				size_t o = (size_t)room_offset + node;					// Coda dei messaggi
				uint32_t count = 0, tail = 0, stride = sizeof(RMX_MSG);
				auto Get = [&](size_t offset) { uint32_t v = 0; if (o + offset + 4 <= data.size()) memcpy(&v, &data[o + offset], 4); return v; };
				if (h.Type == 0)
				{
					count = Get(offsetof(RMX_OBJECT, nMessages));
					tail = sizeof(RMX_OBJECT);
				}
				else if (h.Type == 3)
				{
					count = Get(offsetof(RMX_TRIGGER, nConditions));
					tail = sizeof(RMX_TRIGGER) + sizeof(RMX_TRIGGER_ACTION) * min(Get(offsetof(RMX_TRIGGER, nActions)), 1000u);
				}
				else if (h.Type == 7)
				{
					count = Get(offsetof(RMX_WATER, nMessages));
					tail = sizeof(RMX_WATER);
					stride = 16;
				}
				else if (h.Type == 8)
				{
					count = Get(offsetof(RMX_EMITTER, nMessages));
					tail = sizeof(RMX_EMITTER);
				}
				for (uint32_t m = 0; m < count && m < 100 && o + tail + stride * (m + 1) <= data.size(); m++)
				{
					RMX_MSG message;
					memcpy(&message, &data[o + tail + stride * m], sizeof(message));
					bindings[message.Param].push_back({h.Hash, message.MsgID});
				}
				if (h.BegNext <= node)
					break;
				node = h.BegNext;
			}
		}
	}
	return index;
}


static string EVX_Hash (uint32_t hash)					// Nome dell'hash (dizionario degli script) o valore esadecimale
{
	stringstream ss;
	ss << "0x" << hex << uppercase << setw(8) << setfill('0') << hash;
	string name = AMX_HashName((int32_t)hash);
	return name.empty() ? ss.str() : name + " (" + ss.str() + ")";
}


/*------------------------------------------------------------------------------------------------------------------
Esporta gli Object Template e i template delle porte del file EVX (dopo i gruppi di eventi, vedi EVX_Struct.h) in
\NOMELIVELLO\Scripts\<NOME>_TEMPLATES.txt, con tutti i campi: LEVELBUILD ricostruisce questa parte del file da qui.
Una riga "chiave valore" per campo; le animazioni sono NOME(0xHASH) (vale l'hash, il nome e' quello dei CAL del
livello), 0 = nessuna; i float hanno il testo esatto; le stringhe con byte residui dopo il terminatore hanno anche la
riga <campo>Raw con i 32 bytes in esadecimale.
------------------------------------------------------------------------------------------------------------------*/
static bool EVX_ExportTemplates (const vector <uint8_t> &data, const EVX_HEADER &header, const string &name)
{
	EVX_TEMPLATES_HEADER th;
	if ((size_t)header.Size + sizeof(th) > data.size())
		return false;
	memcpy(&th, &data[header.Size], sizeof(th));
	size_t doors = (size_t)header.Size + sizeof(th) + sizeof(EVX_OBJTEMPLATE) * th.nTemplates;
	if (doors + sizeof(EVX_DOORTEMPLATE) * th.nDoorTemplates > data.size())
	{
		msg(msg::TGT::FILE_CONS, msg::TYP::ERR) << name << ".EVX: templates out of file.";
		return false;
	}
	auto Text = [](const char *s, size_t size, const char *key, stringstream &out)
	{
		size_t len = strnlen(s, size);
		out << "\t" << key << " \"" << string(s, len) << "\"\n";
		bool garbage = false;
		for (size_t i = len; i < size; i++)
			garbage |= s[i] != 0;
		if (garbage)
		{
			out << "\t" << key << "Raw ";
			for (size_t i = 0; i < size; i++)
				out << hex << uppercase << setw(2) << setfill('0') << (unsigned int)(uint8_t)s[i] << dec << setfill(' ');
			out << "\n";
		}
	};
	auto Hex = [](uint32_t v) { char text[16]; snprintf(text, sizeof(text), "0x%08X", v); return string(text); };
	stringstream out;
	out << "// Object Template e template delle porte del livello " << AOD_IO.levelname << " (" << name << ".EVX, dopo i gruppi di eventi).\n";
	out << "// OBJECT_TEMPLATE <indice> <nome>: indice = RMX_OBJECT.ObjectIndex (attributo objectIndex degli oggetti interattivi della ZONE);\n";
	out << "// DoorClass = indice del DOOR_TEMPLATE (-1 nessuno); AnimFileName = CHR/CAL dell'oggetto animato (\"__NULL__\" se non animato).\n";
	out << "// DOOR_TEMPLATE <indice>: animazioni come NOME(0xHASH), vale l'hash; 0 = nessuna. AnimOffset = posizione di Lara rispetto all'oggetto.\n\n";
	out << "TEMPLATES " << th.nTemplates << " " << th.nDoorTemplates << "\n";
	if (th.pad[0] || th.pad[1])
		out << "TemplatesPad " << Hex(th.pad[0]) << " " << Hex(th.pad[1]) << "\n";
	for (uint32_t i = 0; i < th.nTemplates; i++)
	{
		EVX_OBJTEMPLATE o;
		memcpy(&o, &data[header.Size + sizeof(th) + sizeof(EVX_OBJTEMPLATE) * i], sizeof(o));
		string tname = AOD_TemplateName(i, th.nTemplates);
		out << "\nOBJECT_TEMPLATE " << i << " " << (tname.empty() ? "-" : tname) << "\n";
		out << "\tWeight " << o.Weight << "\n";
		out << "\tStrength " << o.Strength << "\n";
		out << "\tFlags " << Hex(o.Flags) << "\n";
		if (o.pAO)
			out << "\tpAO " << Hex(o.pAO) << "\n";
		if (o.pAL)
			out << "\tpAL " << Hex(o.pAL) << "\n";
		out << "\tAnimCloned " << o.AnimCloned << "\n";
		out << "\tDoorClass " << (int32_t)o.DoorClass << "\n";
		out << "\tPuzzleCount " << o.PuzzleCount << "\n";
		out << "\tPuzzleItem " << o.PuzzleItem[0] << " " << o.PuzzleItem[1] << " " << o.PuzzleItem[2] << " " << o.PuzzleItem[3] << "\n";
		out << "\tUserValue " << o.UserValue << "\n";
		out << "\tSubClass " << o.SubClass << "\n";
		out << "\tDisconnectRule " << o.DisconnectRule << "\n";
		out << "\tPad " << o.Pad << "\n";
		Text(o.AnimFileName, sizeof(o.AnimFileName), "AnimFileName", out);
	}
	const map <uint32_t, string> &anims = CAL_LevelAnimationNames();
	for (uint32_t k = 0; k < th.nDoorTemplates; k++)
	{
		EVX_DOORTEMPLATE d;
		memcpy(&d, &data[doors + sizeof(EVX_DOORTEMPLATE) * k], sizeof(d));
		out << "\nDOOR_TEMPLATE " << k << "\n";
		for (unsigned int a = 0; a < 24; a++)
		{
			out << "\t" << EVX_DoorAnimNames[a] << " ";
			if (d.AnimHash[a] == 0)
				out << "0\n";
			else
			{
				map <uint32_t, string>::const_iterator n = anims.find(d.AnimHash[a]);
				out << (n == anims.end() ? "" : n->second) << (n == anims.end() ? Hex(d.AnimHash[a]) : "(" + Hex(d.AnimHash[a]) + ")") << "\n";
			}
		}
		out << "\tNoSequencedAnim " << d.NoSequencedAnim << "\n";
		if (d.Pad[0] || d.Pad[1] || d.Pad[2])
			out << "\tPad " << Hex(d.Pad[0]) << " " << Hex(d.Pad[1]) << " " << Hex(d.Pad[2]) << "\n";
		out << "\tAnimOffset " << MA_Float(d.AnimOffset[0]) << " " << MA_Float(d.AnimOffset[1]) << " " << MA_Float(d.AnimOffset[2]) << " " << MA_Float(d.AnimOffset[3]) << "\n";
		Text(d.DBName, sizeof(d.DBName), "DBName", out);
	}
	ofstream txt(name + "_TEMPLATES.txt");
	if (!txt.is_open())
	{
		msg(msg::TGT::FILE_CONS, msg::TYP::ERR) << "Unable to create " << name << "_TEMPLATES.txt";
		return false;
	}
	txt << out.str();
	msg(msg::TGT::FILE_CONS, msg::TYP::LOG) << "Output: " << name << "_TEMPLATES.txt (" << th.nTemplates << " object templates, " << th.nDoorTemplates << " door templates)";
	return true;
}


/*------------------------------------------------------------------------------------------------------------------
Esporta i gruppi di eventi di un file EVX (vedi EVX_Struct.h) in un file di testo leggibile nella cartella
\NOMELIVELLO\Scripts (<NOME>_EVENTS.txt): per ogni gruppo i nodi della mappa che lo avviano (messaggio ricevuto) e
l'elenco dei messaggi inviati, con destinatario e parametro.
Gli hash vengono sostituiti dai nomi del dizionario degli script (SCX_CollectHashNames) quando sono noti; i destinatari
che sono nodi della mappa (file RMX) sono descritti con tipo, stanza e posizione.
------------------------------------------------------------------------------------------------------------------*/
bool Export_EVX (string filename)
{
	msg(msg::TGT::FILE_CONS, msg::TYP::LOG) << "Reading " << filename;
	SetCurrentDirectory(AOD_IO.folder_level_lpwstr);			// \NOMELIVELLO
	vector <uint8_t> data;
	{
		ifstream evxfile(filename, std::ios::binary);
		if (!evxfile.is_open())
		{
			msg(msg::TGT::FILE_CONS, msg::TYP::ERR) << filename << " not found.";
			return false;
		}
		data.assign(istreambuf_iterator<char>(evxfile), istreambuf_iterator<char>());
	}
	EVX_HEADER header;
	if (data.size() < sizeof(header))
	{
		msg(msg::TGT::FILE_CONS, msg::TYP::ERR) << filename << " is not a valid EVX file.";
		return false;
	}
	memcpy(&header, data.data(), sizeof(header));
	if (header.Version != 8 || sizeof(EVX_HEADER) + (size_t)header.nGroups * sizeof(EVX_GROUP) > data.size())
	{
		msg(msg::TGT::FILE_CONS, msg::TYP::ERR) << filename << " is not a valid EVX file.";
		return false;
	}
	SCX_CollectHashNames();										// Dizionario dei nomi degli hash
	map <uint32_t, vector <EVX_Binding>> bindings;				// Nodi che avviano ogni gruppo
	map <uint32_t, string> nodes = EVX_ReadNodeIndex(bindings);	// Nodi della mappa (destinatari)
	auto Target = [&](uint32_t hash) -> string
	{
		string text = EVX_Hash(hash);
		map <uint32_t, string>::const_iterator node = nodes.find(hash);
		return node == nodes.end() ? text : text + " {" + node->second + "}";
	};

	stringstream out;
	string name = filename.substr(0, filename.find('.'));
	out << "// Gruppi di eventi del livello " << AOD_IO.levelname << " (" << filename << "): " << header.nGroups << " gruppi\n";
	out << "// Ogni gruppo invia i suoi messaggi in ordine quando viene attivato (messaggio di un oggetto a cui e' legato o NM_DISPATCHEVENT).\n";
	out << "// Formato: messaggio -> destinatario [parametro]. <self> = il nodo a cui e' legato il gruppo. Hash senza nome: nomi non salvati nel gioco.\n";
	out << "// Le righe \"<=\" sono i nodi della mappa che avviano il gruppo quando ricevono il messaggio indicato (code RMX_MSG del file RMX).\n\n";
	bool ok = true;
	unsigned int nMessages = 0, nBindings = 0;
	for (uint32_t g = 0; g < header.nGroups; g++)
	{
		EVX_GROUP group;
		memcpy(&group, &data[sizeof(EVX_HEADER) + g * sizeof(EVX_GROUP)], sizeof(group));
		uint32_t count = 0;
		if ((size_t)group.Offset + 4 > data.size())
		{
			msg(msg::TGT::FILE_CONS, msg::TYP::ERR) << filename << ": event group " << g << " out of file.";
			ok = false;
			continue;
		}
		memcpy(&count, &data[group.Offset], 4);
		if ((size_t)group.Offset + 4 + (size_t)count * sizeof(EVX_MESSAGE) > data.size())
		{
			msg(msg::TGT::FILE_CONS, msg::TYP::ERR) << filename << ": event group " << g << " out of file.";
			ok = false;
			continue;
		}
		out << "EVENT GROUP " << EVX_Hash(group.Hash) << "\n";
		for (const EVX_Binding &b : bindings[g])					// Nodi che avviano il gruppo
		{
			out << "  <= " << left << setw(28) << (b.message < EVX_nMessages ? string(EVX_Messages[b.message].name) : "MESSAGE_" + to_string(b.message));
			out << " from " << Target(b.node) << "\n";
			nBindings++;
		}
		for (uint32_t m = 0; m < count; m++)
		{
			EVX_MESSAGE message;
			memcpy(&message, &data[group.Offset + 4 + m * sizeof(EVX_MESSAGE)], sizeof(message));
			uint32_t id = message.Message & EVX_MSG_MASK;
			stringstream line;
			line << "    ";
			if (id < EVX_nMessages)
				line << left << setw(28) << EVX_Messages[id].name;
			else
				line << "MESSAGE_" << left << setw(20) << id;
			line << " -> " << ((message.Message & EVX_MSG_SELF) && message.Target == 0 ? string("<self>") : Target(message.Target));
			if (message.Param)
			{
				string param_name = AMX_HashName((int32_t)message.Param);
				line << "   [" << (param_name.empty() ? to_string(message.Param) : param_name);
				line << " = 0x" << hex << uppercase << message.Param << dec << "]";
			}
			if (id < EVX_nMessages && EVX_Messages[id].description[0])
			{
				string text = line.str();
				text.append(text.size() < 98 ? 100 - text.size() : 2, ' ');
				out << text << "// " << EVX_Messages[id].description << "\n";
			}
			else
				out << line.str() << "\n";
			nMessages++;
		}
		out << "\n";
	}

	// File di testo nella cartella \NOMELIVELLO\Scripts
	CreateDirectory(AOD_IO.folder_scx_lpwstr, NULL);
	if (!SetCurrentDirectory(AOD_IO.folder_scx_lpwstr))
	{
		msg(msg::TGT::FILE_CONS, msg::TYP::ERR) << "Unable to access folder " << AOD_IO.folder_scx << ". Events not exported.";
		return false;
	}
	ofstream txt(name + "_EVENTS.txt");
	if (!txt.is_open())
	{
		msg(msg::TGT::FILE_CONS, msg::TYP::ERR) << "Unable to create " << name << "_EVENTS.txt";
		return false;
	}
	txt << out.str();
	txt.close();
	if (!EVX_ExportTemplates(data, header, name))
		ok = false;
	msg(msg::TGT::FILE_CONS, msg::TYP::LOG) << "Output: " << name << "_EVENTS.txt (" << header.nGroups << " event groups, " << nMessages << " messages, " << nBindings << " node bindings)";
	return ok;
}


/*------------------------------------------------------------------------------------------------------------------
Object Template del livello (EVX_OBJTEMPLATE dopo i gruppi di eventi del file <LIVELLO>.EVX), letti una volta sola.
------------------------------------------------------------------------------------------------------------------*/
const vector <EVX_OBJTEMPLATE> &EVX_GetTemplates ()
{
	static vector <EVX_OBJTEMPLATE> templates;
	static string level;
	if (level == AOD_IO.levelname)
		return templates;
	level = AOD_IO.levelname;
	templates.clear();
	ifstream evx(AOD_IO.folder_level + AOD_IO.levelname + ".EVX", ios::binary);
	vector <uint8_t> data((istreambuf_iterator<char>(evx)), istreambuf_iterator<char>());
	EVX_HEADER header;
	EVX_TEMPLATES_HEADER th;
	if (data.size() < sizeof(header))
		return templates;
	memcpy(&header, data.data(), sizeof(header));
	if ((size_t)header.Size + sizeof(th) > data.size())
		return templates;
	memcpy(&th, &data[header.Size], sizeof(th));
	for (uint32_t t = 0; t < th.nTemplates && t < 10000; t++)
	{
		size_t offset = (size_t)header.Size + sizeof(th) + sizeof(EVX_OBJTEMPLATE) * t;
		if (offset + sizeof(EVX_OBJTEMPLATE) > data.size())
			break;
		EVX_OBJTEMPLATE ot;
		memcpy(&ot, &data[offset], sizeof(ot));
		ot.AnimFileName[31] = 0;
		templates.push_back(ot);
	}
	return templates;
}
