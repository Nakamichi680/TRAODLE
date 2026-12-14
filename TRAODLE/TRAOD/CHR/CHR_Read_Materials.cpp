#include "stdafx.h"
#include "TRAOD/CHR/CHR_Functions.h"
#include "TRAOD/ZONE/ZONE_Functions.h"
#include "TRAOD/ZONE/ZONE_Struct.h"


/*------------------------------------------------------------------------------------------------------------------
Materiali dei personaggi. Il record ha lo stesso formato di quello delle ZONE ma il gioco disegna i personaggi con una
tabella propria (TRAOD_P4.exe, SYS_DRAW_CHAR_BATCHES_VS_PS_MATERIALS::BatchRuns):
tipo (TextureMode senza i 2 bit di blending)
	00 nessuna texture, 04 diffuse, 08 bump, 0C diffuse+bump, 24 diffuse+spec, 2C diffuse+bump+spec,
	44 diffuse+env, 4C env bump, 64 diffuse+env+spec, 6C diffuse+env+bump+spec,
	80 iridescenza (diffuse, bump e rampa di colori nello slot del fur), 84 fur, 88 capelli, 8C metallo,
	90 pelle (diffuse, bump), 94 diffuse+bump autoilluminato (maschera = alfa della bump), 9C vetro
	ogni altro valore: diffuse (le shadow map non esistono sui personaggi)
blending = 2 bit bassi di TextureMode piu' DoubleSided, come chiave dello stato di disegno (Draw_RoomFogBlend):
	0 opaco, 1 alpha blend, 2 additivo, 3 alpha test, 0+DoubleSided sottrattivo, 1+DoubleSided opaco
DoubleSided NON riguarda le facce: il gioco disegna sempre i personaggi senza culling (CULLMODE NONE).
La componente speculare e la rampa dell'iridescenza non hanno un equivalente nel materiale Maya: i valori originali
restano in chrMaterials (usati da LEVELBUILD).
------------------------------------------------------------------------------------------------------------------*/
struct CHR_MATERIAL_USE {				// Cosa usa il materiale, uguale per i due renderer
	string diffuse, bump;				// Nomi delle textures; vuoti = slot non usato
	string bump_slot;					// Texture dello slot bump / env, anche se il rilievo non si usa
	bool env = false;					// Riflesso mascherato dallo slot bump / env
	bool glow = false;					// Autoilluminato (maschera nell'alfa della bump)
	bool transparent = false;			// Alpha test o alpha blend con una diffuse con l'alfa
	Material::BLEND blend = Material::BLEND::NORMAL;
};


static CHR_MATERIAL_USE CHR_MaterialUse (const string &chrname, bool diffuse_transparent, const ZONE_MATERIALS_LIST &m)
{
	auto Slot = [&](int id)
	{
		stringstream s;
		if (id != -1)
			s << AOD_IO.levelname << "_" << chrname << "_Texture_" << id;
		return s.str();
	};

	int type = m.TextureMode & 0xFFFC, blend = m.TextureMode & 0x3;
	bool diffuse = true, bump = false;
	CHR_MATERIAL_USE use;
	switch (type)
	{
	case (0x00):	diffuse = false;							break;		// Nessuna texture
	case (0x08):	diffuse = false;	bump = true;			break;		// Solo bump
	case (0x0C):													// Diffuse + bump
	case (0x2C):													// Diffuse + bump + spec
	case (0x80):													// Iridescenza
	case (0x88):													// Capelli
	case (0x8C):													// Metallo
	case (0x90):	bump = true;								break;		// Pelle
	case (0x94):	bump = true;		use.glow = true;		break;		// Autoilluminato
	case (0x44):													// Diffuse + env
	case (0x64):	use.env = true;								break;		// Diffuse + env + spec
	case (0x4C):													// Env bump
	case (0x6C):													// Diffuse + env + bump + spec
	case (0x9C):	bump = true;		use.env = true;			break;		// Vetro
	case (0x04):													// Diffuse
	case (0x24):													// Diffuse + spec
	case (0x84):													// Fur
	default:														break;
	}
	if (diffuse)
		use.diffuse = Slot(m.DiffuseID);
	use.bump_slot = Slot(m.BumpSpecID);
	if (bump)
		use.bump = use.bump_slot;

	if (blend == 0 && m.DoubleSided)
		use.blend = Material::BLEND::SUBTRACT;
	else if (blend == 2)
		use.blend = Material::BLEND::OVERLAY;						// Additivo
	use.transparent = diffuse_transparent && (blend == 3 || (blend == 1 && !m.DoubleSided));
	return use;
}


static Material CHR_Material_MayaHw20 (const string &chrname, bool diffuse_transparent, const string &material_name, const ZONE_MATERIALS_LIST &m)
{
	CHR_MATERIAL_USE use = CHR_MaterialUse(chrname, diffuse_transparent, m);
	Material mat;
	mat.name = material_name;
	mat.Type = use.env ? Material::TYPE::PHONG : Material::TYPE::LAMBERT;
	mat.color = use.diffuse;
	mat.bump = use.bump;
	if (use.env)
	{
		mat.reflection = use.bump_slot;
		mat.specular_color_R = mat.specular_color_G = mat.specular_color_B = 0;
		mat.reflectivity_color_R = mat.reflectivity_color_G = mat.reflectivity_color_B = 0;
	}
	if (use.glow)
		mat.emissive = use.bump_slot;								// Il writer collega l'alfa della texture al glow
	mat.Blend = use.blend;
	if (use.transparent)
		mat.transparency = use.diffuse;
	return mat;
}


static Material CHR_Material_Arnold (const string &chrname, bool diffuse_transparent, const string &material_name, const ZONE_MATERIALS_LIST &m)
{
	CHR_MATERIAL_USE use = CHR_MaterialUse(chrname, diffuse_transparent, m);
	Material mat;
	mat.name = material_name;
	mat.Type = Material::TYPE::AISTANDARDSURFACE;
	mat.color = use.diffuse;
	mat.bump = use.bump;
	if (use.env && !use.diffuse.empty())							// Il writer colora il riflesso con la diffuse
		mat.specular = use.bump_slot;
	if (use.glow && !use.diffuse.empty())							// Emissione: la diffuse, pesata con l'alfa della bump
	{
		mat.emissive = use.bump_slot;
		mat.self_illum = !use.bump_slot.empty();
	}
	mat.Blend = use.blend;
	if (use.transparent)
		mat.transparency = use.diffuse;
	return mat;
}


/*------------------------------------------------------------------------------------------------------------------
Legge i materiali del file CHR e li aggiunge al file MA. Il record dei materiali ha lo stesso formato di quello dei
file ZONE (il nome del personaggio prende il posto del nome della zona nei nomi di materiali e textures).
------------------------------------------------------------------------------------------------------------------*/
bool CHR_Read_Materials (ifstream &chrfile, const CHR_HEADER &chr_header, string chrname, MA_EXPORT &MA)
{
	CHR_MATERIALS_HEADER chr_materials_header;
	CHR_TEXTURES_HEADER chr_textures_header;
	CHR_TEXTURES_LIST chr_textures_list;

	chrfile.seekg(chr_header.TEXTURE_PTR);
	chrfile.read(reinterpret_cast<char*>(&chr_materials_header.nMaterials), sizeof(chr_materials_header.nMaterials));
	vector <ZONE_MATERIALS_LIST> materials(chr_materials_header.nMaterials);
	static_assert(sizeof(ZONE_MATERIALS_LIST) == sizeof(CHR_MATERIALS_LIST), "Materiali CHR e ZONE devono avere lo stesso formato");
	if (!materials.empty())
		chrfile.read(reinterpret_cast<char*>(materials.data()), materials.size() * sizeof(ZONE_MATERIALS_LIST));

	// Formato di ogni texture (le textures DXT3 e ARGB hanno il canale alfa, usato per la trasparenza)
	chrfile.read(reinterpret_cast<char*>(&chr_textures_header.nTextures), sizeof(chr_textures_header.nTextures));
	vector <uint32_t> texture_format;
	stringstream texture_info;								// Per LEVELBUILD: DXT, ColourBumpShadow, Unknown1 e Mips di ogni texture
	for (unsigned int t = 0; t < chr_textures_header.nTextures && chrfile; t++)
	{
		chrfile.read(reinterpret_cast<char*>(&chr_textures_list), sizeof(chr_textures_list));
		texture_format.push_back(chr_textures_list.DXT);
		texture_info << (t ? " " : "") << chr_textures_list.DXT << " " << chr_textures_list.ColourBumpShadow << " " << chr_textures_list.Unknown1 << " " << chr_textures_list.Mips;
		chrfile.seekg(chr_textures_list.RAWsize, ios_base::cur);
	}
	if (!chrfile)
	{
		msg(msg::TGT::FILE_CONS, msg::TYP::ERR) << "Error reading materials.";
		return false;
	}
	msg(msg::TGT::FILE_CONS, msg::TYP::LOG) << "Number of materials: " << materials.size();
	stringstream material_info;								// Per LEVELBUILD: i 7 campi di ogni materiale
	for (unsigned int m = 0; m < materials.size(); m++)
		material_info << (m ? " " : "") << materials[m].TextureMode << " " << materials[m].DoubleSided << " " << materials[m].Unknown1 << " "
			<< materials[m].DiffuseID << " " << materials[m].ShadowMapID << " " << materials[m].BumpSpecID << " " << materials[m].FurID;
	if (Transform *root = CHR_RootGroup(MA, chrname))
	{
		root->string_attributes.push_back(make_pair(string("chrMaterials"), material_info.str()));
		root->string_attributes.push_back(make_pair(string("chrTextures"), texture_info.str()));
	}

	for (unsigned int m = 0; m < materials.size(); m++)
	{
		bool diffuse_transparent = false;
		int diffuse = materials[m].DiffuseID;
		if (diffuse >= 0 && (unsigned int)diffuse < texture_format.size())
			diffuse_transparent = (texture_format[diffuse] == 861165636 || texture_format[diffuse] == 894720068 || texture_format[diffuse] == 21);	// DXT3/DXT5/ARGB

		stringstream material_name;
		material_name << AOD_IO.levelname << "_" << chrname << "_Material_" << m;
		Material mat;
		switch (TargetRenderer)			// Switch per tipo di output (Maya Hardware 2.0 o Arnold)
		{
		case (1):
			mat = CHR_Material_MayaHw20(chrname, diffuse_transparent, material_name.str(), materials[m]);
			break;
		case (2):
			mat = CHR_Material_Arnold(chrname, diffuse_transparent, material_name.str(), materials[m]);
			break;
		}
		MA.Material.push_back(mat);
	}
	return true;
}
