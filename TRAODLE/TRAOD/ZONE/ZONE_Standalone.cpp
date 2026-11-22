#include "stdafx.h"
#include "Classes.h"
#include "TRAOD/ZONE/ZONE_Functions.h"


/*------------------------------------------------------------------------------------------------------------------
Esportazione di una sola zona, senza console e senza GMX (usata dal level editor, scheda Zones > Load):
    TRAODLE.exe --zone <cartella del livello>\<LIVELLO>.Z## [1|2]
Scrive <cartella del livello>\Zones\<LIVELLO>_Z##.MA e la cartella delle textures. Servono nella cartella del livello il file
RMX (stanze) e, per gli oggetti, le altre zone del livello (si leggono tutte, come nell'esportazione completa). Ultimo parametro:
renderer di Maya, 1 = Hardware 2.0 (predefinito), 2 = Arnold. Ritorna 0 se la zona e' stata esportata.
------------------------------------------------------------------------------------------------------------------*/
int Export_SingleZone (const string &zonepath, int renderer)
{
	TargetRenderer = renderer == 2 ? 2 : 1;
	char full[MAX_PATH] = "";
	if (!GetFullPathNameA(zonepath.c_str(), MAX_PATH, full, nullptr))
	{
		msg(msg::TGT::FILE_CONS, msg::TYP::ERR) << zonepath << ": invalid path.";
		return 1;
	}
	string path = full;
	size_t slash = path.find_last_of("\\/");
	string folder = slash == string::npos ? string() : path.substr(0, slash + 1);
	string file = slash == string::npos ? path : path.substr(slash + 1);
	transform(file.begin(), file.end(), file.begin(), ::toupper);
	size_t z = file.rfind(".Z");
	if (z == string::npos || file.size() != z + 4 || !isdigit((unsigned char)file[z + 2]) || !isdigit((unsigned char)file[z + 3]))
	{
		msg(msg::TGT::FILE_CONS, msg::TYP::ERR) << zonepath << " is not a zone file (<LEVEL>.Z##).";
		return 1;
	}
	{
		ifstream test(path, std::ios::binary);
		if (!test.is_open())
		{
			msg(msg::TGT::FILE_CONS, msg::TYP::ERR) << zonepath << " not found.";
			return 1;
		}
	}
	AOD_IO.levelname = file.substr(0, z);
	AOD_IO.folder_level = folder;
	string reading = folder.size() > 3 ? folder.substr(0, folder.size() - 1) : folder;			// Senza "\" finale (tranne la radice dell'unita')
	mbstowcs(AOD_IO.folder_level_lpwstr, reading.c_str(), MAX);
	AOD_IO.folder_zones = folder + "Zones";
	mbstowcs(AOD_IO.folder_zones_lpwstr, AOD_IO.folder_zones.c_str(), MAX);
	CreateDirectoryA(AOD_IO.folder_zones.c_str(), NULL);
	AOD_IO.folder_zones.append("\\");
	AOD_IO.folder_collisions = folder + "Collisions";
	mbstowcs(AOD_IO.folder_collisions_lpwstr, AOD_IO.folder_collisions.c_str(), MAX);
	AOD_IO.folder_collisions.append("\\");
	WIN32_FIND_DATAA found;
	HANDLE h = FindFirstFileA((folder + "*.Z??").c_str(), &found);							// Tutte le zone del livello
	if (h != INVALID_HANDLE_VALUE)
	{
		do
		{
			string name = found.cFileName;
			transform(name.begin(), name.end(), name.begin(), ::toupper);
			size_t p = name.rfind(".Z");
			if (p != string::npos && name.size() == p + 4 && isdigit((unsigned char)name[p + 2]) && isdigit((unsigned char)name[p + 3]) && name.substr(0, p) == AOD_IO.levelname)
				AOD_IO.AddFileToGMXList(name, AoDFileType::ZONE);
		} while (FindNextFileA(h, &found));
		FindClose(h);
	}
	return Export_ZONE(file) ? 0 : 1;
}
