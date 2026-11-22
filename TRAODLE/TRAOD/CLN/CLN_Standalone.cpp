#include "stdafx.h"
#include "Classes.h"
#include "TRAOD/CLN/CLN_Functions.h"


/*------------------------------------------------------------------------------------------------------------------
Esportazione del solo file delle collisioni, senza console e senza GMX (usata dal level editor, scheda Collisions > Load):
    TRAODLE.exe --cln <cartella del livello>\<LIVELLO>.CLN
Scrive <cartella del livello>\Collisions\<LIVELLO>_collisions.MA (una mesh <LIVELLO>_CollisionMap_Set<N> per set di collisioni)
e Collisions\Collision_Textures. Ritorna 0 se il file e' stato esportato.
------------------------------------------------------------------------------------------------------------------*/
int Export_SingleCLN (const string &clnpath)
{
	char full[MAX_PATH] = "";
	if (!GetFullPathNameA(clnpath.c_str(), MAX_PATH, full, nullptr))
	{
		msg(msg::TGT::FILE_CONS, msg::TYP::ERR) << clnpath << ": invalid path.";
		return 1;
	}
	string path = full;
	size_t slash = path.find_last_of("\\/");
	string folder = slash == string::npos ? string() : path.substr(0, slash + 1);
	string file = slash == string::npos ? path : path.substr(slash + 1);
	transform(file.begin(), file.end(), file.begin(), ::toupper);
	if (file.size() < 5 || file.compare(file.size() - 4, 4, ".CLN") != 0)
	{
		msg(msg::TGT::FILE_CONS, msg::TYP::ERR) << clnpath << " is not a CLN file.";
		return 1;
	}
	{
		ifstream test(path, std::ios::binary);
		if (!test.is_open())
		{
			msg(msg::TGT::FILE_CONS, msg::TYP::ERR) << clnpath << " not found.";
			return 1;
		}
	}
	AOD_IO.levelname = file.substr(0, file.size() - 4);
	AOD_IO.folder_level = folder;
	string reading = folder.size() > 3 ? folder.substr(0, folder.size() - 1) : folder;			// Senza "\" finale (tranne la radice dell'unita')
	mbstowcs(AOD_IO.folder_level_lpwstr, reading.c_str(), MAX);
	AOD_IO.folder_collisions = folder + "Collisions";
	mbstowcs(AOD_IO.folder_collisions_lpwstr, AOD_IO.folder_collisions.c_str(), MAX);
	CreateDirectoryA(AOD_IO.folder_collisions.c_str(), NULL);
	AOD_IO.folder_collisions.append("\\");
	return Export_CLN(file) ? 0 : 1;
}
