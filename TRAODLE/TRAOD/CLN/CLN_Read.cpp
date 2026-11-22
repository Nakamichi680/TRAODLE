#include "stdafx.h"
#include <map>
#include "FBX/FBX_Classes.h"
#include "MA/MA_Classes.h"
#include "TRAOD/CLN/CLN_Struct.h"
#include "Misc_Functions.h"
#include "TRAOD/CLN/CLN_Functions.h"
#include "resource.h"


bool exportOctrees = false;


class Octant
{
public:
	string name = "0";				// Valore di default per primo ottante
	string parent = "";				// Valore di default per primo ottante
	Vec3 Vmin;
	Vec3 Vmax;
	int Ptr_Octant = 0;				// Valore di default per primo ottante
	int Ptr_TList = -1;				// Valore di default per ottanti con discendenti (vanno ignorati ai fini della lettura dei triangoli)
};


bool CLN_Read (string filename, FBX_EXPORT &FBX, MA_EXPORT &MA)
{
	CLN_OCTREE cln_octree;
	vector <Octant> octree (1);

	ifstream clnfile(filename, std::ios::binary);
	if (!clnfile.is_open())
	{
		msg(msg::TGT::FILE_CONS, msg::TYP::ERR) << filename << " not found.";
		return false;
	}

	clnfile.read(reinterpret_cast<char*>(&cln_octree.PtrToParent), sizeof(cln_octree.PtrToParent));		// Il primo PtrToParent è sempre FFFFFFFFh
	
	if (cln_octree.PtrToParent != 4294967295)		// Se il file CLN non è valido
	{
		msg(msg::TGT::FILE_CONS, msg::TYP::ERR) << filename << " is not a valid CLN file.";
		return false;
	}

	// Memorizzazione inizio blocco CLN_TRIANGLE
	clnfile.read(reinterpret_cast<char*>(&cln_octree.Ptr_TList), sizeof(cln_octree.Ptr_TList));			// Dimensione del blocco CLN_TRIANGLE
	clnfile.seekg(20, ios_base::cur);
	clnfile.read(reinterpret_cast<char*>(&cln_octree.nDescendants), sizeof(cln_octree.nDescendants));
	clnfile.seekg(80 * (cln_octree.nDescendants + 1));
	streamoff triangle_position = clnfile.tellg();

	msg(msg::TGT::FILE, msg::TYP::LOG) << "Number of octants: " << cln_octree.nDescendants + 1;
	msg(msg::TGT::FILE, msg::TYP::LOG) << "Number of triangles: " << cln_octree.Ptr_TList / 48;

	// Creazione layer collisioni per file Maya ASCII
	stringstream layername1, layername2;
	layername1 << AOD_IO.levelname << "_Collisions";
	layername2 << layername1.str() << "_octree";
	Layer collisions_layer, octree_layer;
	collisions_layer.name = layername1.str();
	collisions_layer.Label_ARGB = 0xFFFDBC2E;
	octree_layer.name = layername2.str();
	octree_layer.Label_ARGB = 0xFFFDBC2E;
	MA.Layer.push_back(collisions_layer);			// Layer collisioni in mesh singola
	if (exportOctrees)
		MA.Layer.push_back(octree_layer);				// Layer octree

	vector <string> attribute_list;
	vector <int> triangle_set(cln_octree.Ptr_TList / 48, 0);					// Set di collisioni di ogni triangolo (dalle TLIST; 0 = sempre attivo)

	// LETTURA COLLISIONI IN BASE ALL'OCTREE ED ESPORTAZIONE IN BOUNDING BOXES OCTREES
	// Lettura octree
	for (unsigned int o = 0; o < octree.size(); o++)
	{
		clnfile.seekg(octree[o].Ptr_Octant);																// Posiziona l'indice di lettura all'inizio dell'ottante
		clnfile.read(reinterpret_cast<char*>(&cln_octree.PtrToParent), sizeof(cln_octree.PtrToParent));		// PtrToParent
		clnfile.read(reinterpret_cast<char*>(&octree[o].Ptr_TList), sizeof(cln_octree.Ptr_TList));			// Puntatore a inizio lista triangoli per quell'ottante
		clnfile.seekg(4, ios_base::cur);																	// Salta Unknown2
		clnfile.read(reinterpret_cast<char*>(&cln_octree.nChildren), sizeof(cln_octree.nChildren));
		clnfile.read(reinterpret_cast<char*>(&cln_octree.ChildrenIndices), sizeof(cln_octree.ChildrenIndices));
		clnfile.read(reinterpret_cast<char*>(&octree[o].Vmin.x), sizeof(cln_octree.Xmin));
		clnfile.read(reinterpret_cast<char*>(&octree[o].Vmin.y), sizeof(cln_octree.Ymin));
		clnfile.read(reinterpret_cast<char*>(&octree[o].Vmin.z), sizeof(cln_octree.Zmin));
		clnfile.read(reinterpret_cast<char*>(&cln_octree.nDescendants), sizeof(cln_octree.nDescendants));
		clnfile.read(reinterpret_cast<char*>(&octree[o].Vmax.x), sizeof(cln_octree.Xmax));
		clnfile.read(reinterpret_cast<char*>(&octree[o].Vmax.y), sizeof(cln_octree.Ymax));
		clnfile.read(reinterpret_cast<char*>(&octree[o].Vmax.z), sizeof(cln_octree.Zmax));
		clnfile.read(reinterpret_cast<char*>(&cln_octree.nTriangles), sizeof(cln_octree.nTriangles));
		octree[o].Vmin.x *= 1024;
		octree[o].Vmin.y *= 1024;
		octree[o].Vmin.z *= 1024;
		octree[o].Vmax.x *= 1024;
		octree[o].Vmax.y *= 1024;
		octree[o].Vmax.z *= 1024;

		for (unsigned int c = 0; c < 8; c++)		// Viene usato Ptr_Child1 per tutti gli 8 discendenti dell'ottante
		{
			clnfile.read(reinterpret_cast<char*>(&cln_octree.Ptr_Child1), sizeof(cln_octree.Ptr_Child1));
			if (cln_octree.Ptr_Child1 > 0)
			{
				stringstream ss1;
				ss1 << octree[o].name << "_" << c;
				Octant temp_octant;
				temp_octant.name = ss1.str();
				temp_octant.parent = octree[o].name;
				temp_octant.Ptr_Octant = cln_octree.Ptr_Child1;
				octree.push_back(temp_octant);
			}
		}

		// Creazione gruppo
		stringstream ss1, ss2;
		ss1 << AOD_IO.levelname << "_CLN_OCTANT_" << octree[o].name;
		ss2 << AOD_IO.levelname << "_CLN_OCTANT_" << octree[o].parent;
		Transform octant_group;
		octant_group.name = ss1.str();
		if (!octree[o].parent.empty())
		{
			octant_group.parent = ss2.str();
			octant_group.FBX_parent = hashID(ss2.str(), "Group");
		}
		octant_group.layer = octree_layer.name;
		if (exportOctrees)
		{
			FBX.Group.push_back(octant_group);
			MA.Transform.push_back(octant_group);
		}

		// Creazione parallelepipedo ottante
		stringstream ss3;
		ss3 << AOD_IO.levelname << "_CLN_OCTANT_" << octree[o].name << "_box";
		if (exportOctrees)
		{
			FBX.Geometry.push_back(DrawBox(ss3.str(), ss1.str(), octree_layer.name, octree[o].Vmin, octree[o].Vmax, 0x25FDBC2E));
			MA.Mesh.push_back(DrawBox(ss3.str(), ss1.str(), octree_layer.name, octree[o].Vmin, octree[o].Vmax, 0x25FDBC2E));
		}



		// Esportazione triangoli per ottanti senza discendenti


		if (cln_octree.nChildren == 0)
		{
			clnfile.seekg(triangle_position + octree[o].Ptr_TList);
			CLN_TLIST cln_tlist;
			unsigned int t = 0;
			while (t < cln_octree.nTriangles)
			{
				clnfile.read(reinterpret_cast<char*>(&cln_tlist.attribute), sizeof(cln_tlist.attribute));
				clnfile.read(reinterpret_cast<char*>(&cln_tlist.padding), sizeof(cln_tlist.padding));
				clnfile.read(reinterpret_cast<char*>(&cln_tlist.nIndices), sizeof(cln_tlist.nIndices));
				if (cln_tlist.nIndices > 0)
				{
					stringstream meshname;
					meshname << ss1.str() << "_tris_" << t;
					Mesh temp_mesh;
					temp_mesh.name = meshname.str();
					temp_mesh.parent = ss1.str();
					temp_mesh.FBX_parent = hashID(ss1.str(), "Group");
					temp_mesh.layer = octree_layer.name;
					temp_mesh.nV = cln_tlist.nIndices * 3;
					temp_mesh.uv_set1_flag = temp_mesh.uv_set2_flag = temp_mesh.normals_flag = temp_mesh.tangents_flag = temp_mesh.binormals_flag = temp_mesh.vcolors_flag = false;
					for (unsigned int i = 0; i < cln_tlist.nIndices; i++)
					{
						clnfile.read(reinterpret_cast<char*>(&cln_tlist.Index), sizeof(cln_tlist.Index));
						if (cln_tlist.Index < triangle_set.size())
							triangle_set[cln_tlist.Index] = cln_tlist.padding;
						streamoff old_position = clnfile.tellg();
						clnfile.seekg(triangle_position + cln_tlist.Index * 48);
						Vec3 v0, v1, v2;
						unsigned int MissingAxis, Unknown;
						CLN_Get_Triangle(clnfile, v0, v1, v2, MissingAxis, Unknown);
						clnfile.seekg(old_position);
						temp_mesh.X.push_back(v0.x);
						temp_mesh.X.push_back(v1.x);
						temp_mesh.X.push_back(v2.x);
						temp_mesh.Y.push_back(v0.y);
						temp_mesh.Y.push_back(v1.y);
						temp_mesh.Y.push_back(v2.y);
						temp_mesh.Z.push_back(v0.z);
						temp_mesh.Z.push_back(v1.z);
						temp_mesh.Z.push_back(v2.z);
						Face triangle;
						triangle.v1 = i * 3;		triangle.v2 = i * 3 + 1;		triangle.v3 = i * 3 + 2;
						temp_mesh.Face.push_back(triangle);
					}
					if (exportOctrees)
					{
						FBX.Geometry.push_back(temp_mesh);
						MA.Mesh.push_back(temp_mesh);
					}
				}
				t += cln_tlist.nIndices;
			}
		}
	}	
	
	// LETTURA INTERA GEOMETRIA DELLE COLLISIONI ED ESPORTAZIONE IN UNA MESH PER SET (NOMELIVELLO_CollisionMap_Set<N>)
	clnfile.seekg(triangle_position);

	std::map <int, Mesh> set_meshes;
	for (unsigned int i = 0; i < (cln_octree.Ptr_TList / 48); i++)
	{
		int set = triangle_set[i];
		auto found = set_meshes.find(set);
		if (found == set_meshes.end())
		{
			Mesh created;
			stringstream meshname;
			meshname << AOD_IO.levelname << "_CollisionMap_Set" << set << "_Mesh";			// Il gruppo del set ha il nome NOMELIVELLO_CollisionMap_Set<N>
			created.name = meshname.str();
			created.layer = collisions_layer.name;
			created.uv_set2_flag = created.normals_flag = created.tangents_flag = created.binormals_flag = created.vcolors_flag = created.doublesided = false;
			created.multimaterial = true;
			found = set_meshes.insert(make_pair(set, created)).first;
		}
		Mesh &cln_mesh = found->second;
		unsigned int local = (unsigned int)cln_mesh.Face.size();					// Indice del triangolo nella mesh del suo set
		Vec3 v1, v2, v3;
		unsigned int MissingAxis, attribute, composition, mapping, bitattrib;
		CLN_Get_Triangle(clnfile, v1, v2, v3, MissingAxis, attribute);
		composition = attribute & 0xFF;					// bits 0-7: Materiale della superficie (legno, pietra, metallo, neve, ecc.)
		mapping = (attribute >> 8) & 0x3;				// bits 8-9 (2 bits): Tipo di superficie (None, Floor, Ceiling)
		bitattrib = (attribute >> 10) & 0xFFF;			// bits 10-31 (22 bits): Interazione (morte, scale, parete scalabile, scivolo, ecc.)

		stringstream ssmaterial;
		string attribute_string = CLN_GetAttributeName(composition, mapping, bitattrib);
		ssmaterial << "ColMat_" << attribute_string;
		string temp = ssmaterial.str();
		vector <ObjectGroup>::iterator it;
		it = find_if(cln_mesh.Groups.begin(), cln_mesh.Groups.end(), [&temp](const ObjectGroup& current) {return current.material_name == temp; });
		if (it == cln_mesh.Groups.end())
		{
			ObjectGroup temp_group;
			temp_group.material_name = temp;
			temp_group.FaceIDs.push_back(local);
			cln_mesh.Groups.push_back(temp_group);
		}
		else
			cln_mesh.Groups[distance(cln_mesh.Groups.begin(), it)].FaceIDs.push_back(local);
		if (find(attribute_list.begin(), attribute_list.end(), attribute_string) == attribute_list.end())
			attribute_list.push_back(attribute_string);

		// Aggiunta coordinate vertici
		cln_mesh.X.push_back(v1.x);
		cln_mesh.X.push_back(v2.x);
		cln_mesh.X.push_back(v3.x);
		cln_mesh.Y.push_back(v1.y);
		cln_mesh.Y.push_back(v2.y);
		cln_mesh.Y.push_back(v3.y);
		cln_mesh.Z.push_back(v1.z);
		cln_mesh.Z.push_back(v2.z);
		cln_mesh.Z.push_back(v3.z);

		// Ottimizzazione UV per evitare texture stretching
		Vec3 edge1 = v2 - v1;
		Vec3 edge2 = v3 - v1;
		Vec3 normal = edge1.cross(edge2).normalized();
		Vec3 tangent = edge1.normalized();							// asse U
		Vec3 bitangent = normal.cross(tangent).normalized();		// asse V
		Vec2 uv1(0.0f, 0.0f);										// origine
		Vec2 uv2((v2 - v1).dot(tangent), (v2 - v1).dot(bitangent));
		Vec2 uv3((v3 - v1).dot(tangent), (v3 - v1).dot(bitangent));
		cln_mesh.U1.push_back(uv1.u / 768.0f);
		cln_mesh.V1.push_back(uv1.v / 768.0f);
		cln_mesh.U1.push_back(uv2.u / 768.0f);
		cln_mesh.V1.push_back(uv2.v / 768.0f);
		cln_mesh.U1.push_back(uv3.u / 768.0f);
		cln_mesh.V1.push_back(uv3.v / 768.0f);

		// Aggiunta indici spigoli triangolo
		Face triangle;
		triangle.v1 = local * 3;		triangle.v2 = local * 3 + 1;		triangle.v3 = local * 3 + 2;
		cln_mesh.Face.push_back(triangle);
	}

	for (auto &entry : set_meshes)
	{
		entry.second.nV = (unsigned int)entry.second.X.size();
		FBX.Geometry.push_back(entry.second);						// Inserimento collisioni (una mesh per set) nel vettore mesh del file FBX
		Transform set_group;										// Gruppo del set (solo file MA): il PRJ associa l'ID del set a questo gruppo
		set_group.name = AOD_IO.levelname + "_CollisionMap_Set" + to_string(entry.first);
		MA.Transform.push_back(set_group);
		Mesh in_group = entry.second;
		in_group.parent = set_group.name;
		MA.Mesh.push_back(in_group);
	}
	msg(msg::TGT::FILE, msg::TYP::LOG) << "Collision sets: " << set_meshes.size();

	// Creazione cartella per textures collisioni
	AOD_IO.folder_temp = AOD_IO.folder_collisions;
	AOD_IO.folder_temp.append("Collision_Textures");
	mbstowcs(AOD_IO.folder_temp_lpwstr, AOD_IO.folder_temp.c_str(), MAX);
	CreateDirectory(AOD_IO.folder_temp_lpwstr, NULL);		// Crea la cartella \NOMELIVELLO\Collisions\Collision_Textures
	SetCurrentDirectory(AOD_IO.folder_temp_lpwstr);

	// Creazione materiali e textures per composition
	for (unsigned int k = 0; k < attribute_list.size(); k++)
	{
		stringstream ssmaterial, diffuse, texture_name, pathfilename, filename;
		ssmaterial << "ColMat_" << attribute_list[k];
		diffuse << "ColTex_" << attribute_list[k];
		Material mat;
		mat.name = ssmaterial.str();
		mat.Type = Material::TYPE::LAMBERT;
		mat.color = diffuse.str();
		MA.Material.push_back(mat);

		Texture tex;
		texture_name << "ColTex_" << attribute_list[k];
		filename << "ColTex_" << attribute_list[k] << ".tga";
		pathfilename << AOD_IO.folder_temp << "\\" << filename.str();
		tex.name = texture_name.str();
		tex.filename = pathfilename.str();
		MA.Texture.push_back(tex);
		SaveTGAResource(CLN_GetResource(attribute_list[k]), filename.str());
	}

	return true;
}