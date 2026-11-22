#include "stdafx.h"
#include "Classes.h"
#include "TRAOD/CHR/CHR_Functions.h"
#include "TRAOD/CAL/CAL_Functions.h"


/*------------------------------------------------------------------------------------------------------------------
Esportazione di un solo file CHR, senza console e senza GMX (usata dal level editor, "Add new node" dei personaggi):
    TRAODLE.exe --chr <file.CHR> <cartella del livello> [1|2]
Scrive <cartella del livello>\Characters\<NOME>.MA e <NOME>_Textures (materiali e textures con il nome del livello della
cartella). Legge dalla cartella del CHR i file TMT del suo volto (stesso nome, nome di cui il personaggio e' una variante o
nome che inizia con quello del personaggio: le regole di CHR_Read_Morphs). Ultimo parametro: renderer di Maya, 1 = Hardware 2.0
(predefinito), 2 = Arnold. Ritorna 0 se il personaggio e' stato esportato. Gli oggetti animati (magic "NODE") hanno bisogno della
zona e del livello: non sono supportati.
------------------------------------------------------------------------------------------------------------------*/
int Export_SingleCHR (const string &chrpath, const string &levelfolder, int renderer)
{
	TargetRenderer = renderer == 2 ? 2 : 1;
	size_t slash = chrpath.find_last_of("\\/");
	string source_folder = slash == string::npos ? string() : chrpath.substr(0, slash + 1);
	string file = slash == string::npos ? chrpath : chrpath.substr(slash + 1);
	transform(file.begin(), file.end(), file.begin(), ::toupper);
	if (file.size() < 5 || file.compare(file.size() - 4, 4, ".CHR") != 0)
	{
		msg(msg::TGT::FILE_CONS, msg::TYP::ERR) << chrpath << " is not a CHR file.";
		return 1;
	}
	string chrname = file.substr(0, file.size() - 4);
	string level = levelfolder;
	while (!level.empty() && (level.back() == '\\' || level.back() == '/'))
		level.pop_back();
	size_t ls = level.find_last_of("\\/");
	AOD_IO.levelname = ls == string::npos ? level : level.substr(ls + 1);
	transform(AOD_IO.levelname.begin(), AOD_IO.levelname.end(), AOD_IO.levelname.begin(), ::toupper);
	if (AOD_IO.levelname.empty())
	{
		msg(msg::TGT::FILE_CONS, msg::TYP::ERR) << "Invalid level folder.";
		return 1;
	}
	{
		ifstream test(chrpath, std::ios::binary);
		char magic[4] = {};
		if (!test.read(magic, 4))
		{
			msg(msg::TGT::FILE_CONS, msg::TYP::ERR) << chrpath << " not found or empty.";
			return 1;
		}
		if (memcmp(magic, "NODE", 4) == 0)
		{
			msg(msg::TGT::FILE_CONS, msg::TYP::ERR) << chrpath << " is an animated object (NODE): it can only be exported with its level.";
			return 2;
		}
	}
	AOD_IO.folder_level = source_folder;										// Cartella di lettura: CHR e TMT del personaggio
	string reading = source_folder.empty() ? string(".") : source_folder.substr(0, source_folder.size() - 1);
	mbstowcs(AOD_IO.folder_level_lpwstr, reading.c_str(), MAX);
	CreateDirectoryA(level.c_str(), NULL);										// Cartella del livello e Characters
	AOD_IO.folder_characters = level + "\\Characters";
	mbstowcs(AOD_IO.folder_characters_lpwstr, AOD_IO.folder_characters.c_str(), MAX);
	CreateDirectoryA(AOD_IO.folder_characters.c_str(), NULL);
	AOD_IO.folder_characters.append("\\");
	WIN32_FIND_DATAA found;
	HANDLE h = FindFirstFileA((source_folder + "*.TMT").c_str(), &found);
	if (h != INVALID_HANDLE_VALUE)
	{
		do
		{
			string name = found.cFileName, stem;
			transform(name.begin(), name.end(), name.begin(), ::toupper);
			stem = name.substr(0, name.find('.'));
			if (chrname.compare(0, stem.size(), stem) == 0 || stem.compare(0, chrname.size(), chrname) == 0)
				AOD_IO.AddFileToGMXList(name, AoDFileType::TMT);
		} while (FindNextFileA(h, &found));
		FindClose(h);
	}
	return Export_CHR(file) ? 0 : 1;
}


/*------------------------------------------------------------------------------------------------------------------
Esportazione delle animazioni di un solo file CAL, senza console e senza GMX (usata dal level editor, aggiunta di un personaggio):
    TRAODLE.exe --cal <file.CAL> <cartella del livello>
Scrive <cartella del livello>\Animations\<NOME CAL>\ (un MA per animazione, l'FBX, eventi e regole di passaggio). Legge dalla cartella
del CAL i CHR (scheletro: serve un CHR con lo stesso numero di bones animate del CAL, le regole di Export_CAL), i TMT / TMS e i POS.
Ritorna 0 se il CAL e' stato letto; se nessun CHR corrisponde le animazioni non vengono scritte (solo gli eventi): l'editor controlla
che la cartella delle animazioni contenga i MA.
------------------------------------------------------------------------------------------------------------------*/
int Export_SingleCAL (const string &calpath, const string &levelfolder)
{
	TargetRenderer = 1;
	size_t slash = calpath.find_last_of("\\/");
	string source_folder = slash == string::npos ? string() : calpath.substr(0, slash + 1);
	string file = slash == string::npos ? calpath : calpath.substr(slash + 1);
	transform(file.begin(), file.end(), file.begin(), ::toupper);
	if (file.size() < 5 || file.compare(file.size() - 4, 4, ".CAL") != 0)
	{
		msg(msg::TGT::FILE_CONS, msg::TYP::ERR) << calpath << " is not a CAL file.";
		return 1;
	}
	string level = levelfolder;
	while (!level.empty() && (level.back() == '\\' || level.back() == '/'))
		level.pop_back();
	size_t ls = level.find_last_of("\\/");
	AOD_IO.levelname = ls == string::npos ? level : level.substr(ls + 1);
	transform(AOD_IO.levelname.begin(), AOD_IO.levelname.end(), AOD_IO.levelname.begin(), ::toupper);
	if (AOD_IO.levelname.empty())
	{
		msg(msg::TGT::FILE_CONS, msg::TYP::ERR) << "Invalid level folder.";
		return 1;
	}
	AOD_IO.folder_level = source_folder;										// Cartella di lettura: CAL, CHR, TMT, POS
	string reading = source_folder.empty() ? string(".") : source_folder.substr(0, source_folder.size() - 1);
	mbstowcs(AOD_IO.folder_level_lpwstr, reading.c_str(), MAX);
	CreateDirectoryA(level.c_str(), NULL);
	AOD_IO.folder_animations = level + "\\Animations";
	mbstowcs(AOD_IO.folder_animations_lpwstr, AOD_IO.folder_animations.c_str(), MAX);
	CreateDirectoryA(AOD_IO.folder_animations.c_str(), NULL);
	AOD_IO.folder_animations.append("\\");
	for (const pair <const char*, AoDFileType> &t : {make_pair("*.CHR", AoDFileType::CHR), make_pair("*.TMT", AoDFileType::TMT), make_pair("*.TMS", AoDFileType::TMS), make_pair("*.POS", AoDFileType::POS)})
	{
		WIN32_FIND_DATAA found;
		HANDLE h = FindFirstFileA((source_folder + t.first).c_str(), &found);
		if (h == INVALID_HANDLE_VALUE)
			continue;
		do
		{
			string name = found.cFileName;
			transform(name.begin(), name.end(), name.begin(), ::toupper);
			AOD_IO.AddFileToGMXList(name, t.second);
		} while (FindNextFileA(h, &found));
		FindClose(h);
	}
	return Export_CAL(file) ? 0 : 1;
}
