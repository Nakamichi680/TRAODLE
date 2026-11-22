#include "stdafx.h"
#include "Classes.h"
#include "TRAOD/SCX/SCX_Functions.h"


/*------------------------------------------------------------------------------------------------------------------
Esportazione di script senza console e senza GMX (usata dal level editor, finestra degli script):
    TRAODLE.exe --scx <file.SCX> <cartella del livello>    gli script di un SCX: .amx, .asm, .p in <cartella del livello>\Scripts
    TRAODLE.exe --amx <file.amx> <cartella del livello>    il .asm e il .p di un AMX in <cartella del livello>\Scripts
    TRAODLE.exe --asm <file.asm> <cartella del livello>    il .p di un .asm (assemblato in memoria e decompilato) in <cartella del livello>\Scripts
I nomi degli hash si leggono dai file della cartella del file di ingresso (come per l'esportazione di un livello). Ritornano 0 se riusciti.
------------------------------------------------------------------------------------------------------------------*/

namespace {

string Upper (string s)
{
	for (char &c : s)
		c = (char)toupper((unsigned char)c);
	return s;
}


string FolderOf (const string &path)										// Con il backslash finale ("" se manca)
{
	size_t slash = path.find_last_of("\\/");
	return slash == string::npos ? string() : path.substr(0, slash + 1);
}


string FileOf (const string &path)
{
	size_t slash = path.find_last_of("\\/");
	return slash == string::npos ? path : path.substr(slash + 1);
}


string StemOf (const string &path)
{
	string f = FileOf(path);
	size_t dot = f.find_last_of('.');
	return dot == string::npos ? f : f.substr(0, dot);
}


// Cartelle del livello: AOD_IO.folder_level = cartella di lettura (file di ingresso e nomi degli hash), Scripts nel livello di destinazione.
// Le sequenze della telecamera degli SCX vanno in una cartella temporanea (non servono qui)
bool InitFolders (const string &input, const string &levelfolder, const string &output = string())
{
	string level = levelfolder;
	while (!level.empty() && (level.back() == '\\' || level.back() == '/'))
		level.pop_back();
	size_t ls = level.find_last_of("\\/");
	AOD_IO.levelname = Upper(ls == string::npos ? level : level.substr(ls + 1));
	if (AOD_IO.levelname.empty())
	{
		msg(msg::TGT::FILE_CONS, msg::TYP::ERR) << "Invalid level folder.";
		return false;
	}
	string source = FolderOf(input);
	AOD_IO.folder_level = source;
	string reading = source.empty() ? string(".") : source.substr(0, source.size() - 1);
	mbstowcs(AOD_IO.folder_level_lpwstr, reading.c_str(), MAX);
	CreateDirectoryA(level.c_str(), NULL);
	string scripts = level + "\\Scripts";
	if (!output.empty())														// Cartella di uscita diversa (il level editor controlla i file gia' presenti prima di copiarli)
		scripts = output;
	string parent = scripts.substr(0, scripts.find_last_of(0x5C));
	if (!parent.empty() && parent != scripts)
		CreateDirectoryA(parent.c_str(), NULL);
	CreateDirectoryA(scripts.c_str(), NULL);
	AOD_IO.folder_scx = scripts;
	mbstowcs(AOD_IO.folder_scx_lpwstr, scripts.c_str(), MAX);
	AOD_IO.folder_scx.append("\\");
	char temp[MAX_PATH];
	GetTempPathA(MAX_PATH, temp);
	string cameras = string(temp) + "traod_scx_cameras_" + to_string(GetCurrentProcessId());
	CreateDirectoryA(cameras.c_str(), NULL);
	AOD_IO.folder_cameras = cameras;
	mbstowcs(AOD_IO.folder_cameras_lpwstr, cameras.c_str(), MAX);
	AOD_IO.folder_cameras.append("\\");
	auto Scan = [&](const string &dir, bool absolute)							// File della cartella: i nomi degli hash si leggono dai CAL e dai CHR e dai nomi dei file
	{
		WIN32_FIND_DATAA f;
		HANDLE h = FindFirstFileA((dir + "*").c_str(), &f);
		if (h == INVALID_HANDLE_VALUE)
			return;
		do
		{
			if (f.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY)
				continue;
			string name = Upper(f.cFileName), ext = name.substr(name.find_last_of('.') == string::npos ? name.size() : name.find_last_of('.'));
			AoDFileType type = ext == ".CAL" ? AoDFileType::CAL : ext == ".CHR" ? AoDFileType::CHR : AoDFileType::UNKNOWN;
			if (absolute && type == AoDFileType::UNKNOWN)
				continue;
			AOD_IO.AddFileToGMXList(absolute ? dir + name : name, type);
		} while (FindNextFileA(h, &f));
		FindClose(h);
	};
	Scan(source, false);
	if (Upper(source) != Upper(level + "\\"))
		Scan(level + "\\", true);
	return true;
}


void RemoveCameras ()
{
	string folder = AOD_IO.folder_cameras;
	WIN32_FIND_DATAA f;
	HANDLE h = FindFirstFileA((folder + "*").c_str(), &f);
	if (h != INVALID_HANDLE_VALUE)
	{
		do
			if (!(f.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY))
				DeleteFileA((folder + f.cFileName).c_str());
		while (FindNextFileA(h, &f));
		FindClose(h);
	}
	if (!folder.empty())
		RemoveDirectoryA(folder.substr(0, folder.size() - 1).c_str());
}


// ---- Assemblatore del .asm scritto da AMX_Disassemble -----------------------------------------------------------------------------------

string Trim (string s)
{
	while (!s.empty() && isspace((unsigned char)s.back()))
		s.pop_back();
	size_t a = 0;
	while (a < s.size() && isspace((unsigned char)s[a]))
		a++;
	return s.substr(a);
}


bool ParseNumber (const string &text, int32_t &value)					// Decimale (anche negativo) o esadecimale con 0x
{
	string t = Trim(text);
	if (t.empty())
		return false;
	char *end = nullptr;
	long long v = strtoll(t.c_str(), &end, t.compare(0, 2, "0x") == 0 || t.compare(0, 3, "-0x") == 0 ? 16 : 10);
	if (*end)
		return false;
	value = (int32_t)(uint32_t)(unsigned long long)v;
	return true;
}


bool ParseLabel (const string &text, int32_t &address)					// L_XXXX
{
	string t = Trim(text);
	if (t.compare(0, 2, "L_") != 0 || t.size() < 3)
		return false;
	char *end = nullptr;
	unsigned long v = strtoul(t.c_str() + 2, &end, 16);
	if (*end)
		return false;
	address = (int32_t)v;
	return true;
}


// Assembla il testo in un AMX (non compresso, stessa struttura che AMX_Load legge) e lo carica; false con il motivo in error
bool AssembleAsm (const string &text, AMX_SCRIPT &amx, string &error)
{
	vector <AMX_SYMBOL> publics, natives, pubvars, tags;
	int version = 6, vm = 6, flags = 0, stack = 2048, main_at = -1;
	vector <AMX_INSTRUCTION> code;
	vector <int32_t> data;
	map <string, int32_t> function;										// Nome -> indirizzo (etichette "Nome:" seguite dal proc)
	vector <pair <int, string>> pending;									// Istruzioni con operando simbolico da risolvere: (indice, nome)
	string pending_label;
	enum {HEADER, CODE, DATA} part = HEADER;
	string table;
	istringstream in(text);
	string line;
	int number = 0;
	uint32_t next_address = 0;
	AMX_INSTRUCTION *casetbl = nullptr;
	bool after_casetbl = false;
	while (getline(in, line))
	{
		number++;
		while (!line.empty() && (line.back() == '\r' || line.back() == '\n'))
			line.pop_back();
		string t = Trim(line);
		if (t.empty())
			continue;
		if (t == ".CODE" || t == ".DATA")
		{
			part = t == ".CODE" ? CODE : DATA;
			casetbl = nullptr;
			continue;
		}
		if (part == HEADER || t[0] == ';')
		{
			if (t[0] != ';')
				continue;
			string c = Trim(t.substr(1));
			if (c.compare(0, 14, "Small 2.x AMX ") == 0)
			{
				int a = 0, b = 0;
				unsigned int f = 0;
				if (sscanf(c.c_str(), "Small 2.x AMX - file version %d, required VM version %d, flags 0x%x", &a, &b, &f) == 3)
				{
					version = a;
					vm = b;
					flags = (int)f & ~0x0004;							// L'immagine che si scrive non e' compressa
				}
			}
			else if (c.compare(0, 5, "size ") == 0)
			{
				int sz, code_bytes, data_bytes, heap;
				if (sscanf(c.c_str(), "size %d, code %d bytes, data %d bytes, stack/heap %d bytes", &sz, &code_bytes, &data_bytes, &heap) == 4)
					stack = heap;
			}
			else if (c.compare(0, 8, "main at ") == 0)
				main_at = (int)strtoul(c.c_str() + 8, nullptr, 16);
			else if (c == "Publics" || c == "Natives" || c == "Public variables" || c == "Tags")
				table = c;
			else if (!table.empty() && !c.empty() && part == HEADER)
			{
				istringstream ss(c);
				string a, name;
				ss >> a >> name;
				if (a.empty() || name.empty())
					continue;
				AMX_SYMBOL s;
				s.address = (uint32_t)strtoul(a.c_str(), nullptr, table == "Natives" ? 10 : 16);
				s.name = name;
				(table == "Publics" ? publics : table == "Natives" ? natives : table == "Tags" ? tags : pubvars).push_back(s);
			}
			continue;
		}
		if (part == DATA)
		{
			size_t semi = t.find(';');
			istringstream ss(semi == string::npos ? t : t.substr(0, semi));
			string a;
			ss >> a;															// Indirizzo
			string cell;
			while (ss >> cell)
				data.push_back((int32_t)(uint32_t)strtoul(cell.c_str(), nullptr, 16));
			continue;
		}
		// .CODE
		if (casetbl && (t.compare(0, 8, "default ") == 0 || t.compare(0, 5, "case ") == 0))
		{
			size_t arrow = t.find("->");
			int32_t target;
			if (arrow == string::npos || !ParseLabel(t.substr(arrow + 2), target))
			{
				error = "line " + to_string(number) + ": invalid case";
				return false;
			}
			if (t.compare(0, 8, "default ") == 0)
				casetbl->param[1] = target;
			else
			{
				int32_t value;
				if (!ParseNumber(t.substr(5, arrow - 5), value))
				{
					error = "line " + to_string(number) + ": invalid case value";
					return false;
				}
				casetbl->param.push_back(value);
				casetbl->param.push_back(target);
			}
			continue;
		}
		if (t.back() == ':')													// Etichetta: "Nome:" (funzione) o "L_XXXX:" (salto, indirizzo implicito)
		{
			string name = t.substr(0, t.size() - 1);
			if (name.compare(0, 2, "L_") != 0)
				pending_label = name;
			continue;
		}
		istringstream ss(t);
		string a, op;
		ss >> a >> op;
		if (a.empty() || op.empty())
			continue;
		AMX_INSTRUCTION ins;
		ins.address = (uint32_t)strtoul(a.c_str(), nullptr, 16);
		if (ins.address != next_address && !after_casetbl)
		{
			error = "line " + to_string(number) + ": the address " + a + " does not follow the previous instruction";
			return false;
		}
		after_casetbl = false;
		next_address = ins.address;
		ins.opcode = -1;
		for (int k = 0; k < OP_NUM_OPCODES; k++)
			if (op == AMX_Opcodes[k].name)
				ins.opcode = k;
		if (ins.opcode < 0)
		{
			error = "line " + to_string(number) + ": unknown instruction " + op;
			return false;
		}
		if (!pending_label.empty())
		{
			function[pending_label] = (int32_t)ins.address;
			pending_label.clear();
		}
		string rest;
		getline(ss, rest);
		size_t semi = rest.find(';');
		if (semi != string::npos)
			rest = rest.substr(0, semi);
		if (ins.opcode == OP_CASETBL)
		{
			ins.param = {0, 0};
			code.push_back(ins);
			casetbl = &code.back();
			after_casetbl = true;												// L'istruzione successiva ha l'indirizzo dopo la tabella (verificato alla fine)
			continue;
		}
		rest = Trim(rest);
		if (!rest.empty())
		{
			string item;
			istringstream ps(rest);
			while (getline(ps, item, ','))
			{
				int32_t v;
				if (ParseNumber(item, v))
					ins.param.push_back(v);
				else if (ParseLabel(item, v))
					ins.param.push_back(v);
				else
				{
					pending.push_back(make_pair((int)code.size() * 16 + (int)ins.param.size(), Trim(item)));	// Nome di funzione (call)
					ins.param.push_back(0);
				}
			}
		}
		if ((int)ins.param.size() != AMX_Opcodes[ins.opcode].nParams)
		{
			error = "line " + to_string(number) + ": " + op + " needs " + to_string(AMX_Opcodes[ins.opcode].nParams) + " operand(s)";
			return false;
		}
		next_address += 4 * (1 + (uint32_t)ins.param.size());
		code.push_back(ins);
		casetbl = nullptr;
	}
	// Gli indirizzi dopo un casetbl: ricalcolo (le istruzioni gia' lette hanno l'indirizzo scritto nel file, lo verifichiamo ricalcolando in ordine)
	{
		uint32_t a = 0;
		for (AMX_INSTRUCTION &ins : code)
		{
			if (ins.opcode == OP_CASETBL)
				ins.param[0] = (int32_t)((ins.param.size() - 2) / 2);
			if (ins.address != a)
			{
				error = "the address of the instruction after a casetbl is not " + to_string(a);
				return false;
			}
			a += 4 * (1 + (uint32_t)ins.param.size());
		}
	}
	for (auto &p : pending)													// Funzioni chiamate per nome (func_XXXX = indirizzo)
	{
		int32_t address = 0;
		bool found = false;
		auto f = function.find(p.second);
		if (f != function.end())
		{
			address = f->second;
			found = true;
		}
		else if (p.second.compare(0, 5, "func_") == 0)
		{
			address = (int32_t)strtoul(p.second.c_str() + 5, nullptr, 16);
			found = true;
		}
		else
			for (const AMX_SYMBOL &s : publics)
				if (s.name == p.second)
				{
					address = (int32_t)s.address;
					found = true;
				}
		if (!found)
		{
			error = "unknown function or operand \"" + p.second + "\"";
			return false;
		}
		code[p.first / 16].param[p.first % 16] = address;
	}

	// Immagine AMX: header, tabelle da 64 bytes, codice, dati
	uint32_t code_bytes = 0;
	for (const AMX_INSTRUCTION &ins : code)
		code_bytes += 4 * (1 + (uint32_t)ins.param.size());
	uint32_t data_bytes = (uint32_t)data.size() * 4;
	const int def = 64;
	int32_t tables = (int32_t)sizeof(AMX_HEADER);
	AMX_HEADER h;
	memset(&h, 0, sizeof(h));
	h.magic = 0xF1E0;
	h.file_version = (uint8_t)version;
	h.amx_version = (uint8_t)vm;
	h.flags = (uint16_t)flags;
	h.defsize = def;
	h.publics = tables;
	h.natives = h.publics + def * (int32_t)publics.size();
	h.libraries = h.natives + def * (int32_t)natives.size();
	h.pubvars = h.libraries;
	h.tags = h.pubvars + def * (int32_t)pubvars.size();
	h.cod = h.tags + def * (int32_t)tags.size();
	h.dat = h.cod + (int32_t)code_bytes;
	h.hea = h.dat + (int32_t)data_bytes;
	h.stp = h.hea + stack;
	h.cip = main_at;
	h.size = h.hea;
	vector <char> image(h.size, 0);
	memcpy(image.data(), &h, sizeof(h));
	auto Table = [&](int32_t at, const vector <AMX_SYMBOL> &t)
	{
		for (size_t i = 0; i < t.size(); i++)
		{
			char *p = image.data() + at + i * def;
			memcpy(p, &t[i].address, 4);
			strncpy(p + 4, t[i].name.c_str(), def - 5);
		}
	};
	Table(h.publics, publics);
	Table(h.natives, natives);
	Table(h.pubvars, pubvars);
	Table(h.tags, tags);
	char *p = image.data() + h.cod;
	for (const AMX_INSTRUCTION &ins : code)
	{
		int32_t cell = ins.opcode;
		memcpy(p, &cell, 4);
		p += 4;
		for (int32_t v : ins.param)
		{
			memcpy(p, &v, 4);
			p += 4;
		}
	}
	if (!data.empty())
		memcpy(p, data.data(), data_bytes);
	return AMX_Load(image.data(), (uint32_t)image.size(), amx);
}

}		// namespace


int Export_SingleSCX (const string &scxpath, const string &levelfolder, const string &output, const string &owners_file)
{
	if (!InitFolders(scxpath, levelfolder, output))
		return 1;
	string file = Upper(FileOf(scxpath));
	if (file.size() < 5 || file.compare(file.size() - 4, 4, ".SCX") != 0)
	{
		msg(msg::TGT::FILE_CONS, msg::TYP::ERR) << scxpath << " is not an SCX file.";
		return 1;
	}
	AOD_IO.levelname = StemOf(file);												// I nomi originali degli script dipendono dal livello del file SCX
	bool ok = Export_SCX(file);
	if (!owners_file.empty())												// Per il level editor: script e proprietari (righe "script<TAB>oggetti") da mettere nel progetto
	{
		ofstream owners(owners_file, ios::binary);
		owners << SCX_IndexText;
	}
	RemoveCameras();
	return ok ? 0 : 1;
}


int Export_SingleAMX (const string &amxpath, const string &levelfolder)
{
	if (!InitFolders(amxpath, levelfolder))
		return 1;
	ifstream in(amxpath, ios::binary | ios::ate);
	if (!in)
	{
		msg(msg::TGT::FILE_CONS, msg::TYP::ERR) << amxpath << " not found.";
		return 1;
	}
	vector <char> data((size_t)in.tellg());
	in.seekg(0);
	in.read(data.data(), data.size());
	SetCurrentDirectoryA((AOD_IO.folder_level.empty() ? string(".") : AOD_IO.folder_level).c_str());
	SCX_CollectHashNames();
	AMX_SCRIPT amx;
	if (!AMX_Load(data.data(), (uint32_t)data.size(), amx))
		return 1;
	SetCurrentDirectoryA(AOD_IO.folder_scx.c_str());								// Il nome del file scritto nell'intestazione e' quello relativo, come nell'esportazione di un livello
	string stem = StemOf(amxpath);
	bool ok = AMX_Disassemble(amx, stem + ".asm");
	ok = AMX_Decompile(amx, stem + ".p") && ok;
	RemoveCameras();
	return ok ? 0 : 1;
}


int Export_SingleASM (const string &asmpath, const string &levelfolder)
{
	if (!InitFolders(asmpath, levelfolder))
		return 1;
	ifstream in(asmpath, ios::binary);
	if (!in)
	{
		msg(msg::TGT::FILE_CONS, msg::TYP::ERR) << asmpath << " not found.";
		return 1;
	}
	string text((istreambuf_iterator <char> (in)), istreambuf_iterator <char> ());
	SetCurrentDirectoryA((AOD_IO.folder_level.empty() ? string(".") : AOD_IO.folder_level).c_str());
	SCX_CollectHashNames();
	AMX_SCRIPT amx;
	string error;
	if (!AssembleAsm(text, amx, error))
	{
		msg(msg::TGT::FILE_CONS, msg::TYP::ERR) << asmpath << ": " << error;
		RemoveCameras();
		return 1;
	}
	SetCurrentDirectoryA(AOD_IO.folder_scx.c_str());
	bool ok = AMX_Decompile(amx, StemOf(asmpath) + ".p");
	RemoveCameras();
	return ok ? 0 : 1;
}


// Strumento di sviluppo: scrive in un file i nomi degli hash (hash e nome) che SCX_CollectHashNames ricava dai file di una cartella di livello, per
// costruire l'elenco dei nomi noti (SCX_KnownHashes.inc): TRAODLE.exe --hashnames <cartella del livello> <file di uscita>
int Export_HashNames (const string &folder, const string &output)
{
	string dir = folder;
	while (!dir.empty() && (dir.back() == '\\' || dir.back() == '/'))
		dir.pop_back();
	AOD_IO.levelname = Upper(StemOf(dir));
	AOD_IO.folder_level = dir + "\\";
	mbstowcs(AOD_IO.folder_level_lpwstr, dir.c_str(), MAX);
	WIN32_FIND_DATAA f;
	HANDLE h = FindFirstFileA((dir + "\\*").c_str(), &f);
	if (h != INVALID_HANDLE_VALUE)
	{
		do
		{
			if (f.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY)
				continue;
			string name = Upper(f.cFileName), ext = name.substr(name.find_last_of('.') == string::npos ? name.size() : name.find_last_of('.'));
			AOD_IO.AddFileToGMXList(name, ext == ".CAL" ? AoDFileType::CAL : ext == ".CHR" ? AoDFileType::CHR : AoDFileType::UNKNOWN);
		} while (FindNextFileA(h, &f));
		FindClose(h);
	}
	SetCurrentDirectoryA(dir.c_str());
	AMX_UseKnownHashes = false;												// Solo i nomi ricavati dai file
	SCX_CollectHashNames();
	ofstream out(output);
	for (const pair <const uint32_t, string> &n : AMX_HashNames)
		out << hex << uppercase << setw(8) << setfill('0') << n.first << "\t" << n.second << "\n";
	return out ? 0 : 1;
}
