#include "stdafx.h"
#include "Misc_Functions.h"
#include "TRAE/CLUSTER/CLUSTER_Functions.h"
#include "TRAE/LVC/LVC_Functions.h"
#include "TRAE/MDC/MDC_Functions.h"
#include "TRAE/TEXSET/TEXSET_Functions.h"
#include "TRAOD/CAM/CAM_Functions.h"
#include "TRAOD/SCX/SCX_Functions.h"
#include "TRAOD/CHR/CHR_Functions.h"
#include "TRAOD/CAL/CAL_Functions.h"
#include "TRAOD/EVX/EVX_Functions.h"
#include "TRAOD/CSS/CSS_Functions.h"
#include "TRAOD/ZONE/ZONE_Functions.h"
#include "TRAOD/GMX/GMX_Functions.h"
#include "TRAOD/RMX/RMX_Functions.h"
#include "TRAOD/CLN/CLN_Functions.h"
#include "TRAOD/CLZ/CLZ_Functions.h"
#include "MA/MA_Functions.h"
#include "TRAOD Remastered/MESH/MESH_Functions.h"
AOD_IO_CLASS AOD_IO;							// Classe Input/Output globale per AoD
AODRemastered_IO_CLASS AODRemastered_IO;		// Classe Input/Output globale per AoD Remastered
AE_IO_CLASS AE_IO;								// Classe Input/Output globale per AE
ofstream msg_file_stream;
mutex mu;
int TargetRenderer;

// SWITCH DI DEBUG (da modificare qui, non in runtime): true = nessun file FBX viene scritto, per nessun tipo di file
// (esportazioni piu' veloci quando servono solo i file MA). Rimettere a false per esportare anche gli FBX.
extern const bool DISABLE_FBX_EXPORT = true;
string version = "0.251105";


int main(int argc, char **argv)
{
	chrono::steady_clock::time_point begin;
	msgInit();
	//FindBestThreadNumber();
	if (argc >= 3 && string(argv[1]) == "--cln")					// Il solo file delle collisioni, senza console (level editor)
		return Export_SingleCLN(argv[2]);
	if (argc >= 3 && string(argv[1]) == "--zone")					// Una sola zona, senza console (level editor)
		return Export_SingleZone(argv[2], argc >= 4 ? atoi(argv[3]) : 1);
	if (argc >= 4 && string(argv[1]) == "--chr")					// Un solo CHR, senza console (level editor)
		return Export_SingleCHR(argv[2], argv[3], argc >= 5 ? atoi(argv[4]) : 1);
	if (argc >= 4 && string(argv[1]) == "--scx")					// Un solo SCX, senza console (level editor)
		return Export_SingleSCX(argv[2], argv[3], argc >= 5 ? argv[4] : string(), argc >= 6 ? argv[5] : string());
	if (argc >= 4 && string(argv[1]) == "--amx")					// Un solo AMX: asm e p (level editor)
		return Export_SingleAMX(argv[2], argv[3]);
	if (argc >= 4 && string(argv[1]) == "--hashnames")
		return Export_HashNames(argv[2], argv[3]);
	if (argc >= 4 && string(argv[1]) == "--asm")					// Un solo .asm: p (level editor)
		return Export_SingleASM(argv[2], argv[3]);
	if (argc >= 4 && string(argv[1]) == "--cal")					// Un solo CAL, senza console (level editor)
		return Export_SingleCAL(argv[2], argv[3]);

	int mode;			// 0 = Tomb Raider Anniversary Edition, 1 = Tomb Raider The Angel of Darkness, 2 = AoD Remastered MESH Exporter

	msg(msg::TGT::CONS, msg::TYP::OVR) << "Mode? 0 - AE, 1 - AoD, 2 - AoD Remastered MSH   ";
	cin >> mode;
	if (mode != 0 && mode != 1 && mode != 2)
		return Fatal_Error_Terminate();
	system("cls");


	switch (mode)
	{
	case 0: {																// TRAE
		msg(msg::TGT::FILE_CONS, msg::TYP::OVR) << "Tomb Raider - Anniversary Edition Level Exporter by Nakamichi680\n";
		msg(msg::TGT::FILE_CONS, msg::TYP::OVR) << "Version " << version << "\n";
		msg(msg::TGT::FILE, msg::TYP::LOG) << "Mode = 0 - AE";

		begin = chrono::steady_clock::now();

		// INIZIALIZZAZIONE FILES E CARTELLE
		msg(msg::TGT::FILE, msg::TYP::LOG) << "Initializing IO";
		if (!AE_IO_Init(argv))			// Se c'è qualsiasi errore in fase di avvio il programma termina
			return Fatal_Error_Terminate();

		msg(msg::TGT::FILE_CONS, msg::TYP::LOG) << "Input filename: " << AE_IO.folder_cluster << AE_IO.file_cluster;

		// ESTRAZIONE FILES DAL CLUSTER
		msg(msg::TGT::FILE, msg::TYP::LOG) << "Unpacking CLUSTER file";
		if (!Export_CLUSTER())
			return Fatal_Error_Terminate();

		// CREAZIONE CARTELLE PER FILE DI OUTPUT
		msg(msg::TGT::FILE, msg::TYP::LOG) << "Creating target folders";
		SetCurrentDirectory(AE_IO.folder_level_lpwstr);
		if (AE_IO.SearchFileInClusterList("", AEFileType::LVC))
			CreateDirectory(AE_IO.folder_geometry_lpwstr, NULL);		// Crea la cartella \NOMELIVELLO\Geometry
		if (AE_IO.SearchFileInClusterList("", AEFileType::TXS))
			CreateDirectory(AE_IO.folder_textures_lpwstr, NULL);		// Crea la cartella \NOMELIVELLO\Textures
		if (AE_IO.SearchFileInClusterList("", AEFileType::MDC))
			CreateDirectory(AE_IO.folder_models_lpwstr, NULL);			// Crea la cartella \NOMELIVELLO\Models

		// BLOCCO CONVERSIONE FILES ESTRATTI DAL CLUSTER
		msg(msg::TGT::FILE, msg::TYP::LOG) << "*********************************";
		msg(msg::TGT::FILE, msg::TYP::LOG) << "*     Exporting files BEGIN     *";
		msg(msg::TGT::FILE, msg::TYP::LOG) << "*********************************";
		for (unsigned int i = 0; i < AE_IO.clusterfiles.size(); i++)
		{
			switch (AE_IO.clusterfiles[i].type)
			{
			case(AEFileType::LVC):
				if (!Export_LVC(AE_IO.clusterfiles[i].name))
					msg(msg::TGT::FILE_CONS, msg::TYP::ERR) << "LVC exporting completed with error(s)";
				break;
			case(AEFileType::TXS):
				if (!Export_TEXSET(AE_IO.clusterfiles[i].name))
					msg(msg::TGT::FILE_CONS, msg::TYP::ERR) << "TEXSET exporting completed with error(s)";
				break;
			case(AEFileType::AST):
				break;
			case(AEFileType::MDC):
				if (!Export_MDC(AE_IO.clusterfiles[i].name))
					msg(msg::TGT::FILE_CONS, msg::TYP::ERR) << "MDC exporting completed with error(s)";
				break;
			case(AEFileType::SEQ):
				break;
			case(AEFileType::CLU):
				break;
			}
		}
		msg(msg::TGT::FILE, msg::TYP::LOG) << "*********************************";
		msg(msg::TGT::FILE, msg::TYP::LOG) << "*      Exporting files END      *";
		msg(msg::TGT::FILE, msg::TYP::LOG) << "*********************************";
		break;
	}
	/////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

	case 1: {																// TRAOD
		msg(msg::TGT::FILE_CONS, msg::TYP::OVR) << "Tomb Raider - The Angel of Darkness Level Exporter by Nakamichi680\n";
		msg(msg::TGT::FILE_CONS, msg::TYP::OVR) << "Version " << version << "\n";
		msg(msg::TGT::FILE, msg::TYP::LOG) << "Mode = 1 - AOD";

		// SCELTA TARGET RENDERER PER MAYA (MAYA HARDWARE O ARNOLD). INFLUENZA L'ESPORTAZIONE DEI MATERIALI
		msg(msg::TGT::CONS, msg::TYP::OVR) << "\nSelect target renderer:\n  1 - Maya Hardware 2.0\n  2 - Arnold\n";
		cin >> TargetRenderer;
		if (TargetRenderer != 1 && TargetRenderer != 2)
			return Fatal_Error_Terminate();

		begin = chrono::steady_clock::now();

		// INIZIALIZZAZIONE FILES E CARTELLE
		msg(msg::TGT::FILE, msg::TYP::LOG) << "Initializing IO";
		if (!AOD_IO_Init(argv))			// Se c'è qualsiasi errore in fase di avvio il programma termina
			return Fatal_Error_Terminate();

		msg(msg::TGT::FILE_CONS, msg::TYP::LOG) << "Input filename: " << AOD_IO.folder_clzgmx << AOD_IO.file_clzgmx;

		// CONVERSIONE DA CLZ A GMX
		unsigned int sz = AOD_IO.file_clzgmx.size();
		if (AOD_IO.file_clzgmx[sz - 3] == 'C' && AOD_IO.file_clzgmx[sz - 2] == 'L' && AOD_IO.file_clzgmx[sz - 1] == 'Z')
		{
			msg(msg::TGT::FILE_CONS, msg::TYP::LOG) << "CLZ input file detected. Decompressing";
			if (!Decompress_CLZ())
				return Fatal_Error_Terminate();
		}

		// ESTRAZIONE FILES DAL GMX
		msg(msg::TGT::FILE_CONS, msg::TYP::LOG) << "Unpacking GMX file";
		if (!Export_GMX())
			return Fatal_Error_Terminate();

		// CREAZIONE CARTELLE PER FILE DI OUTPUT
		msg(msg::TGT::FILE, msg::TYP::LOG) << "Creating target folders";
		SetCurrentDirectory(AOD_IO.folder_level_lpwstr);
		if (AOD_IO.SearchFileInGMXList("", AoDFileType::CAM) || AOD_IO.SearchFileInGMXList("", AoDFileType::CBH))
			CreateDirectory(AOD_IO.folder_cameras_lpwstr, NULL);		// Crea la cartella \NOMELIVELLO\Cameras
		if (AOD_IO.SearchFileInGMXList("", AoDFileType::RMX))
			CreateDirectory(AOD_IO.folder_rooms_lpwstr, NULL);			// Crea la cartella \NOMELIVELLO\Rooms
		if (AOD_IO.SearchFileInGMXList("", AoDFileType::ZONE))
			CreateDirectory(AOD_IO.folder_zones_lpwstr, NULL);			// Crea la cartella \NOMELIVELLO\Zones
		if (AOD_IO.SearchFileInGMXList("", AoDFileType::CHR))
			CreateDirectory(AOD_IO.folder_characters_lpwstr, NULL);		// Crea la cartella \NOMELIVELLO\Characters
		if (AOD_IO.SearchFileInGMXList("", AoDFileType::CAL) || AOD_IO.SearchFileInGMXList("", AoDFileType::POS) ||
			AOD_IO.SearchFileInGMXList("", AoDFileType::XXX) || AOD_IO.SearchFileInGMXList("", AoDFileType::TMS))
			CreateDirectory(AOD_IO.folder_animations_lpwstr, NULL);		// Crea la cartella \NOMELIVELLO\Animations
		if (AOD_IO.SearchFileInGMXList("", AoDFileType::CLN))
			CreateDirectory(AOD_IO.folder_collisions_lpwstr, NULL);		// Crea la cartella \NOMELIVELLO\Collisions
		if (AOD_IO.SearchFileInGMXList("", AoDFileType::SCX) || AOD_IO.SearchFileInGMXList("", AoDFileType::EVX))
		{
			if (!CreateDirectory(AOD_IO.folder_scx_lpwstr, NULL) && GetLastError() != ERROR_ALREADY_EXISTS)	// Crea la cartella NOMELIVELLO\Scripts
				msg(msg::TGT::FILE_CONS, msg::TYP::ERR) << "Unable to create folder " << AOD_IO.folder_scx << " (error " << GetLastError() << ")";
			else
				msg(msg::TGT::FILE, msg::TYP::DBG) << "Scripts folder: " << AOD_IO.folder_scx;
		}

		// BLOCCO CONVERSIONE FILES ESTRATTI DAL GMX
		msg(msg::TGT::FILE, msg::TYP::LOG) << "*********************************";
		msg(msg::TGT::FILE, msg::TYP::LOG) << "*     Exporting files BEGIN     *";
		msg(msg::TGT::FILE, msg::TYP::LOG) << "*********************************";

		for (unsigned int i = 0; i < AOD_IO.gmxfiles.size(); i++)
		{
			switch (AOD_IO.gmxfiles[i].type)
			{
			case(AoDFileType::RMX):
				if (!Export_RMX(AOD_IO.gmxfiles[i].name))
					msg(msg::TGT::FILE_CONS, msg::TYP::ERR) << "RMX exporting completed with error(s)";
				msg(msg::TGT::FILE_CONS, msg::TYP::LOG) << "";
				break;
			case(AoDFileType::ZONE):
				if (!Export_ZONE(AOD_IO.gmxfiles[i].name))
					msg(msg::TGT::FILE_CONS, msg::TYP::ERR) << "ZONE exporting completed with error(s)";
				msg(msg::TGT::FILE_CONS, msg::TYP::LOG) << "";
				break;
			case(AoDFileType::CAM):
				if (!Export_CAM(AOD_IO.gmxfiles[i].name))
					msg(msg::TGT::FILE_CONS, msg::TYP::ERR) << "CAM exporting completed with error(s)";
				msg(msg::TGT::FILE_CONS, msg::TYP::LOG) << "";
				break;
			case(AoDFileType::CBH):
				if (!Export_CBH(AOD_IO.gmxfiles[i].name))
					msg(msg::TGT::FILE_CONS, msg::TYP::ERR) << "CBH exporting completed with error(s)";
				msg(msg::TGT::FILE_CONS, msg::TYP::LOG) << "";
				break;
			case(AoDFileType::CLN):
				if (!Export_CLN(AOD_IO.gmxfiles[i].name))
					msg(msg::TGT::FILE_CONS, msg::TYP::ERR) << "CLN exporting completed with error(s)";
				msg(msg::TGT::FILE_CONS, msg::TYP::LOG) << "";
				break;
			case(AoDFileType::CHR):
				if (!Export_CHR(AOD_IO.gmxfiles[i].name))
					msg(msg::TGT::FILE_CONS, msg::TYP::ERR) << "CHR exporting completed with error(s)";
				msg(msg::TGT::FILE_CONS, msg::TYP::LOG) << "";
				break;
			case(AoDFileType::CAL):
				if (!Export_CAL(AOD_IO.gmxfiles[i].name))
					msg(msg::TGT::FILE_CONS, msg::TYP::ERR) << "CAL exporting completed with error(s)";
				msg(msg::TGT::FILE_CONS, msg::TYP::LOG) << "";
				break;
			case(AoDFileType::SCX):
				if (!Export_SCX(AOD_IO.gmxfiles[i].name))
					msg(msg::TGT::FILE_CONS, msg::TYP::ERR) << "SCX exporting completed with error(s)";
				msg(msg::TGT::FILE_CONS, msg::TYP::LOG) << "";
				break;
			case(AoDFileType::EVX):
				if (!Export_EVX(AOD_IO.gmxfiles[i].name))
					msg(msg::TGT::FILE_CONS, msg::TYP::ERR) << "EVX exporting completed with error(s)";
				msg(msg::TGT::FILE_CONS, msg::TYP::LOG) << "";
				break;
			case(AoDFileType::TXT):
				if (!Export_TXT(AOD_IO.gmxfiles[i].name))
					msg(msg::TGT::FILE_CONS, msg::TYP::ERR) << "TXT exporting completed with error(s)";
				msg(msg::TGT::FILE_CONS, msg::TYP::LOG) << "";
				break;
			case(AoDFileType::CSS):
				if (!Export_CSS(AOD_IO.gmxfiles[i].name))
					msg(msg::TGT::FILE_CONS, msg::TYP::ERR) << "CSS exporting completed with error(s)";
				msg(msg::TGT::FILE_CONS, msg::TYP::LOG) << "";
				break;
			}
		}
		if (!Export_CutsceneScenes())								// Scena unica di ogni filmato (attori, oggetti, telecamera)
			msg(msg::TGT::FILE_CONS, msg::TYP::ERR) << "Cutscene scenes exporting completed with error(s)";
		if (!Export_LevelProject())									// Scena master con i riferimenti a tutte le scene
			msg(msg::TGT::FILE_CONS, msg::TYP::ERR) << "Level project scene exporting completed with error(s)";
		msg(msg::TGT::FILE, msg::TYP::LOG) << "*********************************";
		msg(msg::TGT::FILE, msg::TYP::LOG) << "*      Exporting files END      *";
		msg(msg::TGT::FILE, msg::TYP::LOG) << "*********************************";
		break;
	}
	/////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

	case 2: {																// TRAOD Remastered MESH Exporter
		msg(msg::TGT::FILE_CONS, msg::TYP::OVR) << "Tomb Raider - The Angel of Darkness Remastered MESH Exporter by Nakamichi680\n";
		msg(msg::TGT::FILE_CONS, msg::TYP::OVR) << "Version " << version << "\n";
		msg(msg::TGT::FILE, msg::TYP::LOG) << "Mode = 2 - AOD Remastered MESH Exporter";

		begin = chrono::steady_clock::now();

		// INIZIALIZZAZIONE FILES E CARTELLE
		msg(msg::TGT::FILE, msg::TYP::LOG) << "Initializing IO";
		if (!AODRemastered_IO_Init(argv))			// Se c'è qualsiasi errore in fase di avvio il programma termina
			return Fatal_Error_Terminate();

		msg(msg::TGT::FILE_CONS, msg::TYP::LOG) << "Input filename: " << AODRemastered_IO.folder_msh << AODRemastered_IO.file_msh;

		// CREAZIONE CARTELLA PER FILE DI OUTPUT
		msg(msg::TGT::FILE, msg::TYP::LOG) << "Creating target folder";
		CreateDirectory(AODRemastered_IO.folder_object_lpwstr, NULL);		// Crea la cartella \NOMEFILEMESH

		// ESPORTAZIONE GEOMETRIA DAL FILE MSH
		msg(msg::TGT::FILE, msg::TYP::LOG) << "********************************";
		msg(msg::TGT::FILE, msg::TYP::LOG) << "*     Exporting mesh BEGIN     *";
		msg(msg::TGT::FILE, msg::TYP::LOG) << "********************************";
		if (!Export_MESH(AODRemastered_IO.file_msh))
			msg(msg::TGT::FILE_CONS, msg::TYP::ERR) << "MESH exporting completed with error(s)";
		msg(msg::TGT::FILE_CONS, msg::TYP::LOG) << "";
		msg(msg::TGT::FILE, msg::TYP::LOG) << "********************************";
		msg(msg::TGT::FILE, msg::TYP::LOG) << "*      Exporting mesh END      *";
		msg(msg::TGT::FILE, msg::TYP::LOG) << "********************************";
	}
	}

	chrono::steady_clock::time_point end= chrono::steady_clock::now();
	msg(msg::TGT::FILE_CONS, msg::TYP::LOG) << green << "Operation completed in " << chrono::duration_cast<chrono::seconds>(end - begin).count() << " seconds." << dark_white;
	SetConsoleTitle(AOD_IO.Console_OldTitle);													// Ripristina il vecchio nome della barra della console
	cout << endl;
	system("pause");
	msg_file_stream.close();
	return 0;
}
