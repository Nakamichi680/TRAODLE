#pragma once


/*------------------------------------------------------------------------------------------------------------------
File di progetto del livello (<LIVELLO>\Project\<LIVELLO>.PRJ), scritto da TRAODLE, aperto e salvato dal level editor, letto da
LEVELBUILD. E' il file attorno a cui ruota tutto il progetto. Contiene tutto tranne le mesh e le texture, che restano nelle scene
Maya (e nei file DDS/TGA): l'elenco delle scene con lo stato di caricamento, le impostazioni dell'editor e le sezioni di testo
con i dati che non stanno nelle scene (eventi, template, script). Gli attributi dei nodi restano nelle scene Maya.

Formato (testo, righe terminate da CRLF, lette anche con LF):
	TRAODPRJ 1
	level <LIVELLO>
	scene <percorso>|<namespace>|<1 caricata, 0 no>		percorso relativo alla cartella del livello (quella che contiene Project)
	zone <ID zona>|<scena>|<gruppo>|<1 caricata, 0 no>		zona: scena Maya (percorso come "scene") e gruppo che contiene le stanze
	colmesh <ID set>|<scena>|<nodo>			set di collisioni: mesh o gruppo (con le mesh sotto) di una scena Maya che entra nel set; piu' righe per set, anche di
											scene diverse. I set sono quelli che hanno almeno una riga
	static <scena>|<nodo>|<flag>				geometria statica: nodo (gruppo o mesh) di una scena Maya; flag 1 = "Don't clip" (non tagliare)
	override <scena>|<nodo>|<t x y z>|<r x y z>|<s x y z>	trasformazione sovrapposta a un nodo della scena (un campo vuoto = quello della scena)
	copy <nome>|<scena>|<sorgente>|<t x y z>|<r x y z>|<s x y z>|<flag>	copia di un nodo statico con trasformazione propria
	slot <ID slot>|<scena>|<gruppo>			slot di oggetto (indice nelle tabelle PS2_OBJ delle zone, uguale in tutte): scena Maya della zona e gruppo con la
										geometria (gruppo radice dell'oggetto, mesh figlie), da cui il level editor mostra l'oggetto nella libreria
	fake <indice>|<ID zona>|<slot>|<x> <y> <z>|<sx> <sy> <sz>|<1 segue la telecamera, 0 no>|<etichetta>	Fake: sfondo lontano (posizione e scala nel mondo), mesh = slot
	set <chiave> <valore>						impostazioni dell'editor
	@@ <nome sezione>						inizio di una sezione di testo, fino alla riga "@@ end" o alla sezione seguente
	  ...righe di testo (quelle che iniziano con "@@" hanno una "@" in piu')...
Sezioni: "events" (testo di Scripts\<LIVELLO>_EVENTS.txt), "templates" (_TEMPLATES.txt), "script <nome>.p" (sorgente
decompilato di uno script, il nome senza spazi).
------------------------------------------------------------------------------------------------------------------*/
struct PRJ_SCENE {
	string path, ns;									// Percorso relativo al file di progetto (con /), namespace
	bool loaded = true;
};

// Associazione ID -> gruppo di una scena Maya (zone e set di collisioni). Il nome del gruppo e' libero (non si deduce dall'ID); le
// scene e i gruppi non associati a nessun ID non entrano nel livello. Il gruppo di una zona contiene le stanze e gli oggetti della
// zona, quello di un set le mesh figlie (di solito una)
struct PRJ_LINK {
	int id = 0;
	string path, group;									// Scena (percorso relativo come PRJ_SCENE) e nome del gruppo
	bool loaded = true;									// Associato ma non caricato nell'editor se false
	bool Assigned () const { return !path.empty() && !group.empty(); }		// Senza scena e gruppo l'ID resta in elenco (riga dell'editor) ma non entra nel livello
};

// Slot di oggetto: dove si trova la geometria dell'oggetto (nome del file Maya con il percorso, nome del gruppo radice). Se lo slot e' presente in
// piu' zone la geometria e' la stessa (verificato su tutti i livelli originali con piu' zone): se ne elenca una sola
// Nodo (mesh o gruppo con le mesh sotto) di una scena Maya che fa parte di un set di collisioni. Una mesh sta in un solo set
struct PRJ_COLMESH {
	int id = 0;
	string path, node;
};

// Slot di oggetto
struct PRJ_SLOT {
	int id = 0;
	string path, group;
};

// Fake (sfondo lontano disegnato in base alla maschera FakeVisibility della stanza): non e' un nodo di nessuna scena, vive solo nel progetto. index = bit della
// maschera delle stanze, zone = ID della zona che lo contiene, slot = oggetto (geometria) della libreria degli slot, posizione e scala nel mondo
struct PRJ_FAKE {
	int index = 0, zone = 0, slot = 0;
	float pos[3] = {0, 0, 0}, scale[3] = {1, 1, 1};
	bool follow = false;								// Si sposta seguendo la telecamera (NodeFlags bit 8)
	string hash;										// Etichetta del nodo "nome (0xHASH)" o "0xHASH" (non letta dal gioco)
};

// Geometria statica (le mesh delle stanze): link a un nodo di una scena Maya, un gruppo (tutte le mesh sotto di lui) o una mesh. Non ha legame con le
// stanze dell'RMX ne' con le zone: in fase di build ogni stanza prende le mesh che cadono nel suo box (tagliate sul bordo) e le scrive nei file
// delle zone elencate nel suo attributo "zones". La scena Maya non si modifica mai
struct PRJ_STATIC {
	string path, node;									// Scena (percorso relativo come PRJ_SCENE) e nome del nodo (gruppo o transform con mesh)
	bool noclip = false;								// "Don't clip": la mesh entra intera in ogni stanza il cui box la tocca (cielo, sfondi)
};

// Trasformazione che il progetto sovrappone a un nodo di una scena Maya (spostare, ruotare, scalare senza toccare il file): sostituisce i valori
// locali t / r / s del nodo; un componente senza valore (has[i] false) resta quello della scena
struct PRJ_OVERRIDE {
	string path, node;
	bool has[3] = {false, false, false};				// t, r, s
	float t[3] = {0, 0, 0}, r[3] = {0, 0, 0}, s[3] = {1, 1, 1};
};

// Copia di un nodo statico: stessa geometria del nodo sorgente della scena, con trasformazione locale propria (t, r, s complete)
struct PRJ_COPY {
	string name, path, source;							// Nome della copia (unico nel progetto), scena e nodo sorgente
	float t[3] = {0, 0, 0}, r[3] = {0, 0, 0}, s[3] = {1, 1, 1};
	bool noclip = false;
};

// Nodo statico spostato in un altro gruppo (parent vuoto = fuori da ogni gruppo): resta dov'era nel mondo, il file Maya non cambia
struct PRJ_PARENT {
	string path, node, parent;
};

class PRJ_PROJECT {
public:
	string level;
	vector <PRJ_SCENE> scenes;
	vector <PRJ_LINK> zones;					// Ordinati per ID al salvataggio
	vector <PRJ_STATIC> statics;						// Nell'ordine del progetto (e' l'ordine delle mesh nei file delle zone)
	vector <PRJ_STATIC> excludes;						// Nodi tolti da un gruppo collegato (righe "exclude scena|nodo"): ne' loro ne' cio' che sta sotto entrano nel livello
	vector <PRJ_COLMESH> col_meshes;					// Nell'ordine del progetto
	vector <PRJ_PARENT> parents;						// Righe "parent scena|nodo|gruppo"
	vector <PRJ_OVERRIDE> overrides;
	vector <PRJ_COPY> copies;
	vector <PRJ_SLOT> slots;							// Ordinati per ID al salvataggio
	vector <PRJ_FAKE> fakes;								// Ordinati per indice al salvataggio
	vector <pair <string, string>> settings;
	vector <pair <string, string>> sections;			// (nome, testo con righe terminate da \n)

	bool Load (const string &filename, string &error);
	bool Save (const string &filename, string &error) const;
	const string *Section (const string &name) const;	// nullptr se manca
	void SetSection (const string &name, const string &text);
	const string *Setting (const string &key) const;
	void SetSetting (const string &key, const string &value);
	const PRJ_LINK *Zone (int id) const;				// nullptr se l'ID non e' associato
	bool StaticGeometry () const { return !statics.empty() || !copies.empty(); }	// Le mesh delle stanze sono la geometria statica del progetto (non i gruppi delle scene delle zone)
	bool ColSetUsed (int id) const;						// Il set ha almeno un nodo (colmesh)
	string StaticText () const;							// Le righe static / override / copy come nel file (una per riga, senza CR): per l'annulla dell'editor
	void SetStaticText (const string &text);			// Sostituisce static / override / copy con quelle del testo
};

// Testo di una sezione del progetto <cartella del livello>\Project\<LIVELLO>.PRJ (letto una volta e tenuto); false se il progetto o la
// sezione mancano
// Progetto <cartella del livello>\Project\<LIVELLO>.PRJ letto una volta e tenuto (zone e set di collisioni associati a scene e gruppi);
// nullptr se manca o non si legge
const PRJ_PROJECT *PRJ_Level (const string &folder_level, const string &level);
// Dimentica il progetto tenuto: la prossima chiamata lo rilegge (il level editor costruisce piu' volte nello stesso processo)
void PRJ_ResetLevel ();

bool PRJ_LevelSection (const string &folder_level, const string &level, const string &section, string &text);
