#include "stdafx.h"
#include "Classes.h"
#include "MA/MA_Functions.h"
#include "TRAOD/PRJ/PRJ_Project.h"
#include "TRAOD/SCX/SCX_Functions.h"
#include "TRAOD/ZONE/ZONE_Functions.h"


/*------------------------------------------------------------------------------------------------------------------
File di progetto del livello: <LIVELLO>\Project\<LIVELLO>.PRJ (formato in TRAOD/PRJ/PRJ_Project.h), al posto della vecchia scena
master .MA (non piu' scritta). Contiene l'elenco delle scene delle sottocartelle del livello (solo i .ma direttamente nella sottocartella:
Rooms, Zones, Collisions, Cameras, Characters e le scene uniche dei filmati in Animations, non le singole animazioni delle
sottocartelle; percorsi relativi al progetto, namespace <cartella>_<nome>) con lo stato di caricamento (personaggi e filmati
non caricati) e i testi che non stanno nelle scene: gruppi di eventi (Scripts\<LIVELLO>_EVENTS.txt), template
(_TEMPLATES.txt) e sorgenti decompilati degli script (Scripts\*.p). Mesh e texture restano nelle scene e nei file
esportati. Il level editor apre e salva il progetto, LEVELBUILD legge da qui eventi, template e script (se il file manca usa i
file di Scripts). LEVELBUILD ignora il .PRJ nella copia dei file del livello (non e' un file del gioco).
------------------------------------------------------------------------------------------------------------------*/
bool Export_LevelProject ()
{
	struct Ref { string path, ns; bool loaded; };
	vector <Ref> refs;
	vector <string> folders;
	WIN32_FIND_DATAA fd;
	HANDLE h = FindFirstFileA((AOD_IO.folder_level + "*").c_str(), &fd);
	if (h == INVALID_HANDLE_VALUE)
		return false;
	do
		if ((fd.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY) && fd.cFileName[0] != '.' && _stricmp(fd.cFileName, "Project") != 0)
			folders.push_back(fd.cFileName);
	while (FindNextFileA(h, &fd));
	FindClose(h);
	sort(folders.begin(), folders.end());
	for (const string &folder : folders)
	{
		vector <string> scenes;
		h = FindFirstFileA((AOD_IO.folder_level + folder + "\\*.ma").c_str(), &fd);	// Anche .MA (nomi senza distinzione di maiuscole)
		if (h == INVALID_HANDLE_VALUE)
			continue;
		do
			if (!(fd.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY))
				scenes.push_back(fd.cFileName);
		while (FindNextFileA(h, &fd));
		FindClose(h);
		sort(scenes.begin(), scenes.end());
		string lower = folder;
		for (char &c : lower)
			c = (char)tolower((unsigned char)c);
		bool loaded = lower == "rooms" || lower == "zones" || lower == "collisions" || lower == "cameras";
		for (const string &scene : scenes)
		{
			Ref r;
			r.path = folder + "/" + scene;
			r.ns = folder + "_" + scene.substr(0, scene.find_last_of('.'));
			for (char &c : r.ns)
				if (!isalnum((unsigned char)c))
					c = '_';
			r.loaded = loaded;
			refs.push_back(r);
		}
	}
	PRJ_PROJECT project;
	project.level = AOD_IO.levelname;
	for (const Ref &r : refs)
	{
		PRJ_SCENE s;
		s.path = r.path;
		s.ns = r.ns;
		s.loaded = r.loaded;
		project.scenes.push_back(s);
	}
	// Associazioni ID -> gruppo (zone e set di collisioni): le zone sono i file Zones\<LIVELLO>_Z<nn>.MA con il gruppo <LIVELLO>_Z<nn>, i set
	// (righe colmesh) i gruppi di primo livello <LIVELLO>_CollisionMap_Set<N> delle scene in Collisions (mesh figlie). LEVELBUILD e il level editor leggono
	// da qui quali mesh formano ogni zona e ogni set: il nome del gruppo potra' poi cambiare liberamente
	for (const Ref &r : refs)
	{
		string folder = r.path.substr(0, r.path.find('/')), lower = folder;
		for (char &c : lower)
			c = (char)tolower((unsigned char)c);
		string stem = r.path.substr(r.path.find('/') + 1);
		stem = stem.substr(0, stem.find_last_of('.'));
		if (lower == "zones")
		{
			size_t z = stem.rfind("_Z");
			if (z == string::npos || z + 2 >= stem.size() || !isdigit((unsigned char)stem[z + 2]))
				continue;
			PRJ_LINK l;
			l.id = atoi(stem.c_str() + z + 2);
			project.zones.push_back(l);
			// Geometria statica: le mesh enormi (cielo, "Don't clip") per prime, poi i gruppi delle stanze della scena (figli del gruppo della zona con _ROOM_ nel nome).
			// Le zone sono solo numeri: la geometria non e' legata alle stanze dell'RMX, il build la assegna con i box
			for (const string &bg : ZONE_BackgroundMeshes())
				if (bg.compare(0, stem.size() + 6, stem + "_ROOM_") == 0)
				{
					PRJ_STATIC st;
					st.path = r.path;
					st.node = bg;
					st.noclip = true;
					project.statics.push_back(st);
				}
			{
				ifstream zin(AOD_IO.folder_level + r.path, ios::binary);
				string zline;
				while (getline(zin, zline))
				{
					if (zline.compare(0, 24, "createNode transform -n ") != 0)
						continue;
					size_t a = zline.find('"'), b = a == string::npos ? a : zline.find('"', a + 1);
					size_t p = b == string::npos ? b : zline.find(" -p \"", b);
					size_t pe = p == string::npos ? p : zline.find('"', p + 5);
					if (pe == string::npos || zline.substr(p + 5, pe - p - 5) != stem)
						continue;												// Solo i figli diretti del gruppo della zona
					string name = zline.substr(a + 1, b - a - 1);
					if (name.compare(0, stem.size() + 6, stem + "_ROOM_") != 0)
						continue;
					PRJ_STATIC st;
					st.path = r.path;
					st.node = name;
					project.statics.push_back(st);
				}
			}
		}
		else if (lower == "collisions")
		{
			ifstream in(AOD_IO.folder_level + r.path, ios::binary);
			string line, base = AOD_IO.levelname + "_CollisionMap_Set";
			while (getline(in, line))
			{
				if (line.compare(0, 24, "createNode transform -n ") != 0)
					continue;
				size_t a = line.find('"'), b = a == string::npos ? a : line.find('"', a + 1);
				if (b == string::npos || line.find(" -p ", b) != string::npos)
					continue;												// Solo i gruppi di primo livello
				string name = line.substr(a + 1, b - a - 1);
				if (name.size() <= base.size() || _strnicmp(name.c_str(), base.c_str(), base.size()) != 0 || name.find_first_not_of("0123456789", base.size()) != string::npos)
					continue;
				PRJ_COLMESH c;											// Il gruppo del set e' il nodo (le sue mesh figlie): riga colmesh
				c.id = atoi(name.c_str() + base.size());
				c.path = r.path;
				c.node = name;
				project.col_meshes.push_back(c);
			}
		}
	}
	project.fakes = ZONE_Fakes();										// Fake: solo nel progetto
	// Slot di oggetto: scena di zona e gruppo con la geometria (il gruppo e' <LIVELLO>_Z<nn>_..., la scena Zones/<LIVELLO>_Z<nn>.MA). Lo stesso slot
	// in piu' zone ha la stessa geometria: se ne elenca una sola. Il level editor li mostra nella libreria degli oggetti
	for (const pair <const unsigned int, string> &s : ZONE_SlotGroups())
	{
		string prefix = AOD_IO.levelname + "_Z";
		if (s.second.compare(0, prefix.size(), prefix) != 0)
			continue;
		size_t end = s.second.find('_', prefix.size());
		string zone = s.second.substr(0, end);
		for (const Ref &r : refs)
		{
			string lower = r.path;
			for (char &c : lower)
				c = (char)tolower((unsigned char)c);
			string want = "zones/" + zone + ".ma";
			for (char &c : want)
				c = (char)tolower((unsigned char)c);
			if (lower == want)
			{
				PRJ_SLOT slot;
				slot.id = (int)s.first;
				slot.path = r.path;
				slot.group = s.second;
				project.slots.push_back(slot);
				break;
			}
		}
	}
	auto ReadText = [](const string &path, string &text)				// File di testo con righe terminate da \n
	{
		ifstream in(path, ios::binary);
		if (!in.is_open())
			return false;
		text.assign((istreambuf_iterator <char> (in)), istreambuf_iterator <char> ());
		string clean;
		for (char c : text)
			if (c != '\r')
				clean += c;
		text = clean;
		return true;
	};
	string scripts = AOD_IO.folder_level + "Scripts\\", text;
	if (ReadText(scripts + AOD_IO.levelname + "_EVENTS.txt", text))
		project.SetSection("events", text);
	if (ReadText(scripts + AOD_IO.levelname + "_TEMPLATES.txt", text))
		project.SetSection("templates", text);
	if (!SCX_IndexText.empty())												// Script e oggetti che li eseguono (LEVELBUILD ne ricava la tabella dei simboli dell'SCX)
		project.SetSection("script_owners", SCX_IndexText);
	vector <string> sources;
	h = FindFirstFileA((scripts + "*.p").c_str(), &fd);
	if (h != INVALID_HANDLE_VALUE)
	{
		do
			if (!(fd.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY))
				sources.push_back(fd.cFileName);
		while (FindNextFileA(h, &fd));
		FindClose(h);
	}
	sort(sources.begin(), sources.end());
	for (const string &s : sources)
		if (ReadText(scripts + s, text))
			project.SetSection("script " + s, text);

	CreateDirectoryA((AOD_IO.folder_level + "Project").c_str(), nullptr);
	string filename = AOD_IO.folder_level + "Project\\" + AOD_IO.levelname + ".PRJ", error;
	CopyFileA(filename.c_str(), (filename + ".bak").c_str(), FALSE);				// Un progetto gia' modificato dal level editor non si perde: copia di sicurezza
	if (!project.Save(filename, error))
	{
		msg(msg::TGT::FILE_CONS, msg::TYP::ERR) << "Unable to write " << filename << ": " << error;
		return false;
	}
	msg(msg::TGT::FILE_CONS, msg::TYP::LOG) << "Level project: " << filename << " (" << refs.size() << " scenes, " << sources.size() << " scripts)";
	return true;
}
