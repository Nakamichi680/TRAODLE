#include "stdafx.h"
#include "Misc_Functions.h"
#include "MA/MA_Functions.h"
#include "FBX/FBX_Classes.h"
#include "MA/MA_Classes.h"
#include "TRAOD/RMX/RMX_Struct.h"
#include "TRAOD/RMX/RMX_Functions.h"


void RMX_Water (ifstream &rmxfile, string name, string room_name, string layer, ofstream &out, FBX_EXPORT &FBX, MA_EXPORT &MA)
{
	RMX_WATER rmx_water;
	Vec3 WBmin, WBmax;				// Water Box
	streamoff node_start = rmxfile.tellg();
	RMX_WATER full;					// Nodo completo e messaggi (RMX_MSG + 8 bytes a 0 ciascuno)
	rmxfile.read(reinterpret_cast<char*>(&full), sizeof(full));
	vector <RMX_MSG> messages;
	for (uint32_t m = 0; m < full.nMessages && m < 100 && rmxfile; m++)
	{
		RMX_MSG message;
		rmxfile.read(reinterpret_cast<char*>(&message), sizeof(message));
		rmxfile.seekg(8, ios_base::cur);
		messages.push_back(message);
	}
	rmxfile.clear();
	rmxfile.seekg(node_start);

	// Lettura dati acqua dal file RMX
	rmxfile.seekg(32, ios_base::cur);
	rmxfile.read(reinterpret_cast<char*>(&rmx_water.Xpos), sizeof(rmx_water.Xpos));
	rmxfile.read(reinterpret_cast<char*>(&rmx_water.Ypos), sizeof(rmx_water.Ypos));
	rmxfile.read(reinterpret_cast<char*>(&rmx_water.Zpos), sizeof(rmx_water.Zpos));
	rmxfile.seekg(36, ios_base::cur);
	rmxfile.read(reinterpret_cast<char*>(&rmx_water.Xscal), sizeof(rmx_water.Xscal));
	rmxfile.read(reinterpret_cast<char*>(&rmx_water.Yscal), sizeof(rmx_water.Yscal));
	rmxfile.read(reinterpret_cast<char*>(&rmx_water.Zscal), sizeof(rmx_water.Zscal));
	rmxfile.seekg(8, ios_base::cur);
	rmxfile.read(reinterpret_cast<char*>(&rmx_water.Unknown1), sizeof(rmx_water.Unknown1));
	rmxfile.read(reinterpret_cast<char*>(&rmx_water.Unknown2), sizeof(rmx_water.Unknown2));
	rmxfile.seekg(248, ios_base::cur);
	rmxfile.read(reinterpret_cast<char*>(&WBmin.x), sizeof(rmx_water.Xmin));
	rmxfile.read(reinterpret_cast<char*>(&WBmax.x), sizeof(rmx_water.Xmax));
	rmxfile.read(reinterpret_cast<char*>(&WBmin.y), sizeof(rmx_water.Ymin));
	rmxfile.read(reinterpret_cast<char*>(&WBmax.y), sizeof(rmx_water.Ymax));
	rmxfile.read(reinterpret_cast<char*>(&WBmin.z), sizeof(rmx_water.Zmin));
	rmxfile.read(reinterpret_cast<char*>(&WBmax.z), sizeof(rmx_water.Zmax));
	rmxfile.read(reinterpret_cast<char*>(&rmx_water.ARGB_PC), sizeof(rmx_water.ARGB_PC));
	rmxfile.read(reinterpret_cast<char*>(&rmx_water.ARGB_PS2), sizeof(rmx_water.ARGB_PS2));
	rmxfile.read(reinterpret_cast<char*>(&rmx_water.Unknown5), sizeof(rmx_water.Unknown5));
	rmxfile.read(reinterpret_cast<char*>(&rmx_water.Water_roughness), sizeof(rmx_water.Water_roughness));
	rmxfile.read(reinterpret_cast<char*>(&rmx_water.Waterpatch_size), sizeof(rmx_water.Waterpatch_size));
	rmxfile.seekg(4, ios_base::cur);
	rmxfile.read(reinterpret_cast<char*>(&rmx_water.Unknown7), sizeof(rmx_water.Unknown7));
	rmxfile.read(reinterpret_cast<char*>(&rmx_water.Unknown8), sizeof(rmx_water.Unknown8));
	rmxfile.read(reinterpret_cast<char*>(&rmx_water.Unknown9), sizeof(rmx_water.Unknown9));
	rmxfile.seekg(20 + 16 * min(full.nMessages, 100u), ios_base::cur);		// null7, nMessages, null6 e messaggi

	// Esportazione informazioni acqua nel file TXT
	out << left << setw(30) << "	WBmin [X/Y/Z]:" << right << setw(13) << WBmin.x << setw(13) << WBmin.y << setw(13) << WBmin.z << endl;
	out << left << setw(30) << "	WBmax [X/Y/Z]:" << right << setw(13) << WBmax.x << setw(13) << WBmax.y << setw(13) << WBmax.z << endl;
	out << left << setw(30) << "	Position [X/Y/Z]:" << right << setw(13) << rmx_water.Xpos << setw(13) << rmx_water.Ypos << setw(13) << rmx_water.Zpos << endl;
	out << left << setw(30) << "	Scale (half size) [X/Y/Z]:" << right << setw(13) << rmx_water.Xscal << setw(13) << rmx_water.Yscal << setw(13) << rmx_water.Zscal << endl;
	out << "	Water roughness: " << rmx_water.Water_roughness << endl;
	out << "	Waterpatch size: " << rmx_water.Waterpatch_size << endl;
	out << "	Waterpatch color PC: " << std::hex << rmx_water.ARGB_PC << std::dec << endl;
	out << "	Waterpatch color PS2: " << std::hex << rmx_water.ARGB_PS2 << std::dec << endl;
	out << "	Unknown 1: " << rmx_water.Unknown1 << endl;
	out << "	Unknown 2: " << rmx_water.Unknown2 << endl;
	out << "	Unknown 5: " << rmx_water.Unknown5 << endl;
	out << "	Unknown 7: " << rmx_water.Unknown7 << endl;
	out << "	Unknown 8: " << rmx_water.Unknown8 << endl;
	out << "	Unknown 9: " << rmx_water.Unknown9 << endl;

	// Calcolo dimensioni ingame waterpatch
	float width, height;
	unsigned int subdiv_width, subdiv_height;
	subdiv_width = (unsigned int)((WBmax.x - WBmin.x) / (1024 * rmx_water.Waterpatch_size));
	subdiv_height = (unsigned int)((WBmax.y - WBmin.y) / (1024 * rmx_water.Waterpatch_size));
	width = subdiv_width * (1024 * rmx_water.Waterpatch_size);
	height = subdiv_height * (1024 * rmx_water.Waterpatch_size);
	/*msg(msg::TGT::FILE_CONS, msg::TYP::DBG) << "width pre: " << WBmax.x - WBmin.x;
	msg(msg::TGT::FILE_CONS, msg::TYP::DBG) << "height pre: " << WBmax.y - WBmin.y;
	msg(msg::TGT::FILE_CONS, msg::TYP::DBG) << "subdiv_width: " << subdiv_width;
	msg(msg::TGT::FILE_CONS, msg::TYP::DBG) << "subdiv_height: " << subdiv_height;
	msg(msg::TGT::FILE_CONS, msg::TYP::DBG) << "width post: " << width;
	msg(msg::TGT::FILE_CONS, msg::TYP::DBG) << "height post: " << height;
	msg(msg::TGT::FILE_CONS, msg::TYP::DBG) << "depth: " << WBmax.z - WBmin.z;*/

	string name1, name2, name3, name4;
	name1 = name2 = name3 = name4 = name;
	name1.append("_Position");
	name2.append("_Scale");
	name3.append("_waterpatch");
	name4.append("_BOX");

	// Posizione e scala (semi-dimensioni) del nodo: solo nel file FBX. Nel file MA non ci sono piu' (LEVELBUILD li ricava dal box)
	Locator FBX_MA_Water_Locator;
	FBX_MA_Water_Locator.parent = room_name;
	FBX_MA_Water_Locator.layer = layer;						// Nome layer di appartenenza (solo file MA)
	FBX_MA_Water_Locator.FBX_parent = hashID(room_name, "Group");
	FBX_MA_Water_Locator.translate_flag = true;

	FBX_MA_Water_Locator.name = name1;
	FBX_MA_Water_Locator.tX = rmx_water.Xpos;
	FBX_MA_Water_Locator.tY = rmx_water.Ypos;
	FBX_MA_Water_Locator.tZ = rmx_water.Zpos;
	FBX.Locator.push_back(FBX_MA_Water_Locator);			// Inserimento oggetto PS2 nel vettore dei locator del file FBX

	FBX_MA_Water_Locator.name = name2;
	FBX_MA_Water_Locator.tX = rmx_water.Xscal;
	FBX_MA_Water_Locator.tY = rmx_water.Yscal;
	FBX_MA_Water_Locator.tZ = rmx_water.Zscal;
	FBX.Locator.push_back(FBX_MA_Water_Locator);			// Inserimento oggetto PS2 nel vettore dei locator del file FBX
	
	// Esportazione Water Box
	// Attributi dell'acqua sulla Water Box: WaterType, WaterFlags + Validate, Shade, Highlight, Envlight, PerturbType
	Mesh FBX_box = DrawBox(name4, room_name, "", WBmin, WBmax, 0x15007BFF);
	const pair <const char*, int> water_attributes[] = {{"waterType", rmx_water.Unknown5}, {"waterFlags", (int)(rmx_water.Unknown7 & 0xFFFF)},
		{"waterValidate", (int)(rmx_water.Unknown7 >> 16)}, {"shade", (int)(rmx_water.Unknown9 & 0xFF)}, {"highlight", (int)((rmx_water.Unknown9 >> 8) & 0xFF)},
		{"envlight", (int)((rmx_water.Unknown9 >> 16) & 0xFF)}, {"perturbType", (int)(rmx_water.Unknown9 >> 24)}};
	for (const pair <const char*, int> &a : water_attributes)
		FBX_box.int_attributes.push_back(make_pair(string(a.first), a.second));
	Mesh MA_box = DrawBox(name4, room_name, layer, WBmin, WBmax, 0x15007BFF);
	RMX_NodeAttributes(FBX_box, 7, full.Unknown1);											// Valori esatti per LEVELBUILD
	float rotation[3];
	memcpy(rotation, full.null2, sizeof(rotation));
	if (rotation[0] != 0 || rotation[1] != 0 || rotation[2] != 0)
		FBX_box.string_attributes.push_back(make_pair(string("nodeRotate"), RMX_Floats(rotation, 3)));
	char colors[32];
	snprintf(colors, sizeof(colors), "0x%08X 0x%08X", full.ARGB_PC, full.ARGB_PS2);
	FBX_box.string_attributes.push_back(make_pair(string("waterColors"), string(colors)));		// rgb (PC), envrgb (PS2)
	FBX_box.int_attributes.push_back(make_pair(string("viscosity"), (int)full.Water_roughness));
	FBX_box.string_attributes.push_back(make_pair(string("blockSize"), MA_Float(full.Waterpatch_size)));
	if (!messages.empty())
		FBX_box.string_attributes.push_back(make_pair(string("messages"), RMX_MessagesText(messages, "; ")));
	MA_box.int_attributes = FBX_box.int_attributes;
	MA_box.string_attributes = FBX_box.string_attributes;
	MA_box.float_attributes = FBX_box.float_attributes;
	FBX.Geometry.push_back(FBX_box);
	MA.Mesh.push_back(MA_box);

	// Esportazione Water Patch
	PolyPlane waterpatch;
	waterpatch.name = name3;
	waterpatch.parent = room_name;
	waterpatch.layer = layer;
	waterpatch.translate_flag = true;
	waterpatch.Visible = false;
	waterpatch.tX = WBmin.x + width / 2;
	waterpatch.tY = WBmin.y + height / 2;
	waterpatch.tZ = WBmax.z;
	waterpatch.Width = width;
	waterpatch.Height = height;
	waterpatch.Subdiv_Width = subdiv_width;
	waterpatch.Subdiv_Height = subdiv_height;
	MA.PolyPlane.push_back(waterpatch);

	// Esportazione Boss Wave
	BossWave wave;
	wave.name = name;
	wave.parent = room_name;
	wave.layer = layer;
	wave.inputmesh_name = name3;
	wave.rotate_flag = wave.rotate_pivot_flag = wave.scale_pivot_flag = true;
	wave.rX = 90;
	wave.rpX = WBmin.x + width / 2;
	wave.rpY = WBmin.y + height / 2;
	wave.rpZ = WBmax.z;
	wave.spX = WBmin.x + width / 2;
	wave.spY = WBmin.y + height / 2;
	wave.spZ = WBmax.z;
	wave.patchSizeX = max(height, width) * rmx_water.Waterpatch_size;
	wave.patchSizeZ = max(height, width) * rmx_water.Waterpatch_size;
	wave.spaceScale = 0.01f;
	wave.waveHeight = rmx_water.Water_roughness * rmx_water.Waterpatch_size;
	//wave.windSpeed = rmx_water.Water_roughness / rmx_water.Waterpatch_size;
	wave.oceanDepth = WBmax.z - WBmin.z;
	MA.BossWave.push_back(wave);
}