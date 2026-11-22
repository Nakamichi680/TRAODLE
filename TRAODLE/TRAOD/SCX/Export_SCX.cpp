#include "stdafx.h"
#include "AOD_Names.h"
#include "Classes.h"
#include "TRAOD/SCX/SCX_Functions.h"
#include "FBX/FBX_Classes.h"
#include "MA/MA_Classes.h"
#include "TRAOD/RMX/RMX_Functions.h"


/*------------------------------------------------------------------------------------------------------------------
Esporta gli script contenuti in un file SCX. Per ogni script vengono salvati nella cartella \NOMELIVELLO\Scripts:
 - il file AMX originale (.amx)
 - il disassemblato (.asm)
 - lo pseudo-codice Pawn decompilato (.p)
Gli oggetti del livello che eseguono ogni script (SCX_IndexText, righe "script<TAB>oggetti") vanno nella sezione script_owners del progetto (.PRJ).
------------------------------------------------------------------------------------------------------------------*/
string SCX_IndexText;													// Ultimo elenco script / proprietari esportato


bool Export_SCX (string filename)
{
	msg(msg::TGT::FILE_CONS, msg::TYP::LOG) << "Reading " << filename;
	SetCurrentDirectory(AOD_IO.folder_level_lpwstr);			// \NOMELIVELLO
	ifstream scxfile(filename, std::ios::binary | std::ios::ate);
	if (!scxfile.is_open())
	{
		msg(msg::TGT::FILE_CONS, msg::TYP::ERR) << filename << " not found.";
		return false;
	}
	streamoff filesize = scxfile.tellg();
	vector <char> data((size_t)filesize);
	scxfile.seekg(0);
	scxfile.read(data.data(), filesize);
	scxfile.close();

	SCX_HEADER scx_header;
	if (filesize < (streamoff)sizeof(SCX_HEADER))
	{
		msg(msg::TGT::FILE_CONS, msg::TYP::ERR) << filename << " is not a valid SCX file.";
		return false;
	}
	memcpy(&scx_header, data.data(), sizeof(SCX_HEADER));
	if (scx_header.MAGIC != 0x102)
		msg(msg::TGT::FILE_CONS, msg::TYP::WARN) << filename << ": unexpected header value " << scx_header.MAGIC << ".";
	msg(msg::TGT::FILE_CONS, msg::TYP::LOG) << "Number of scripts: " << scx_header.nScriptFiles;

	// Nomi reali degli hash usati negli script, dai file estratti nella cartella del livello (cartella corrente)
	SCX_CollectHashNames();

	// Tabella dei simboli in coda agli script: associa ogni oggetto del livello al suo script (vedi SCX_Struct.h)
	map <uint32_t, vector <uint32_t>> owners;					// Hash dello script -> hash degli oggetti che lo eseguono
	{
		streamoff p = sizeof(SCX_HEADER);
		bool valid = true;
		for (unsigned int s = 0; s < scx_header.nScriptFiles && valid; s++)
		{
			p = (p + 3) & ~3;
			if (p + (streamoff)sizeof(SCX_ENTRY) > filesize)
				valid = false;
			else
			{
				SCX_ENTRY e;
				memcpy(&e, data.data() + p, sizeof(SCX_ENTRY));
				p = ((p + sizeof(SCX_ENTRY) + 15) & ~15) + e.Size;
			}
		}
		p = (p + 3) & ~3;
		uint32_t nSymbols = 0;
		if (valid && p + 4 <= filesize)
			memcpy(&nSymbols, data.data() + p, 4);
		if (!valid || p + 4 + (streamoff)nSymbols * (streamoff)sizeof(SCX_SYMBOL) > filesize)
			msg(msg::TGT::FILE_CONS, msg::TYP::WARN) << filename << ": symbol table not found.";
		else
			for (uint32_t i = 0; i < nSymbols; i++)
			{
				SCX_SYMBOL symbol;
				memcpy(&symbol, data.data() + p + 4 + i * sizeof(SCX_SYMBOL), sizeof(SCX_SYMBOL));
				owners[symbol.Link].push_back(symbol.Hash);
			}
	}

	// \NOMELIVELLO\Scripts (se la cartella non esiste ancora, ad esempio perche' appena cancellata, si riprova a crearla)
	if (!SetCurrentDirectory(AOD_IO.folder_scx_lpwstr))
	{
		CreateDirectory(AOD_IO.folder_scx_lpwstr, NULL);
		if (!SetCurrentDirectory(AOD_IO.folder_scx_lpwstr))
		{
			msg(msg::TGT::FILE_CONS, msg::TYP::ERR) << "Unable to access folder " << AOD_IO.folder_scx << " (error " << GetLastError() << ").";
			return false;
		}
	}
	string basename = filename.substr(0, filename.find(".SCX"));
	string index_text;													// Script e oggetti che li eseguono: nome originale se noto (log di WorldEdit), altrimenti hash; va nel progetto (sezione script_owners)
	bool result = true;
	streamoff pos = sizeof(SCX_HEADER);
	for (unsigned int s = 0; s < scx_header.nScriptFiles; s++)
	{
		// Lettura entry
		SCX_ENTRY scx_entry;
		pos = (pos + 3) & ~3;									// Le entry sono allineate a 4 bytes
		if (pos + (streamoff)sizeof(SCX_ENTRY) > filesize)
		{
			msg(msg::TGT::FILE_CONS, msg::TYP::ERR) << "Unexpected end of file reading script " << s << ".";
			return false;
		}
		memcpy(&scx_entry, data.data() + pos, sizeof(SCX_ENTRY));
		pos = (pos + sizeof(SCX_ENTRY) + 15) & ~15;				// Il blocco dati e' allineato a 16 bytes
		if (pos + scx_entry.Size > filesize)
		{
			msg(msg::TGT::FILE_CONS, msg::TYP::ERR) << "Script " << s << " exceeds the end of file.";
			return false;
		}

		stringstream ssname;
		string original = AOD_ScriptName(s, scx_header.nScriptFiles);
		ssname << basename << "_SCRIPT_" << setw(2) << setfill('0') << s << "_";
		if (original.empty())
			ssname << hex << uppercase << setw(8) << scx_entry.Hash;
		else
			ssname << AOD_MayaName(original);
		string scriptname = ssname.str();

		// Oggetti che eseguono lo script (nome dal database dei personaggi o nome originale del nodo, altrimenti hash)
		stringstream ssowners;
		for (uint32_t h : owners[scx_entry.Hash])
		{
			const RMX_Actor *actor = RMX_GetActorByHash(h);
			if (ssowners.tellp() > 0)
				ssowners << ", ";
			if (actor)
				ssowners << actor->Name;
			else if (!AOD_NodeName(h).empty())
				ssowners << AOD_NodeName(h);
			else
				ssowners << "0x" << hex << uppercase << setw(8) << setfill('0') << h;
		}
		index_text += scriptname + "\t" + (ssowners.tellp() > 0 ? ssowners.str() : string("-")) + "\n";
		if (ssowners.tellp() > 0)
			msg(msg::TGT::FILE_CONS, msg::TYP::LOG) << scriptname << " is run by: " << ssowners.str();

		// Lettura AMX
		AMX_SCRIPT amx;
		if (!AMX_Load(data.data() + pos, scx_entry.Size, amx))
		{
			msg(msg::TGT::FILE_CONS, msg::TYP::ERR) << scriptname << " skipped.";
			result = false;
			pos += scx_entry.Size;
			continue;
		}
		msg(msg::TGT::FILE, msg::TYP::LOG) << scriptname << ": " << amx.publics.size() << " publics, " << amx.natives.size() << " natives, " << amx.code.size() << " instructions.";
		if (scx_entry.Size != (uint32_t)(amx.header.size + amx.header.stp))		// Il blocco contiene sempre l'AMX seguito da stp bytes di spazzatura
			msg(msg::TGT::FILE, msg::TYP::WARN) << scriptname << ": unexpected block size " << scx_entry.Size << " (AMX " << amx.header.size << " + stp " << amx.header.stp << ").";

		// Salvataggio AMX originale
		ofstream amxfile(scriptname + ".amx", std::ios::binary);
		amxfile.write(data.data() + pos, amx.header.size);
		amxfile.close();
		msg(msg::TGT::FILE_CONS, msg::TYP::LOG) << "Output filename: " << scriptname << ".amx";

		if (!AMX_Disassemble(amx, scriptname + ".asm"))
			result = false;
		else
			msg(msg::TGT::FILE_CONS, msg::TYP::LOG) << "Output filename: " << scriptname << ".asm";

		if (!AMX_Decompile(amx, scriptname + ".p"))
			result = false;
		else
			msg(msg::TGT::FILE_CONS, msg::TYP::LOG) << "Output filename: " << scriptname << ".p";

		if (!SCX_ExportCameraTracks(amx, scriptname))			// Sequenze animate della telecamera
			result = false;

		pos += scx_entry.Size;
	}
	SCX_IndexText = index_text;												// Va nel progetto (sezione script_owners di Export_LevelProject)
	return result;
}
