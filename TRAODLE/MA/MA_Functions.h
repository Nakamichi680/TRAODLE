#pragma once
#include "MA/MA_Classes.h"

void MA_Export (string output_filename, MA_EXPORT &MA);

void MA_Write_Header (MA_EXPORT &MA);

void MA_Write_Animation (unsigned int a, MA_EXPORT &MA);

string MA_Write_Animation_Subroutine (MA_KeyTimeValue *Data);

void MA_Write_PointLight (unsigned int l, MA_EXPORT &MA);

void MA_Write_Camera (unsigned int c, MA_EXPORT &MA);

void MA_Write_Locator (unsigned int l, MA_EXPORT &MA);

void MA_Write_DefaultNodes (MA_EXPORT &MA);

void MA_Write_Transform (unsigned int t, MA_EXPORT &MA);
void MA_Write_Attributes (stringstream &out, const vector <pair <string, int>> &ints, const vector <pair <string, float>> &floats, const vector <pair <string, string>> &strings);
string MA_Float (float value);				// Testo esatto di un float (7 cifre se bastano, altrimenti 8-9)

void MA_Write_Mesh (const Mesh& mesh, MA_EXPORT &MA);

void MA_Write_DisplayLayer (unsigned int l, MA_EXPORT &MA);

void MA_Write_NurbsSurface (unsigned int n, MA_EXPORT &MA);

void MA_Write_NurbsCurve (unsigned int n, MA_EXPORT &MA);

void MA_Write_Texture (unsigned int t, MA_EXPORT &MA);

void MA_Write_Material_Empty(unsigned int m, MA_EXPORT &MA);

void MA_Write_Material_Lambert(unsigned int m, MA_EXPORT &MA);

void MA_Write_Material_Phong(unsigned int m, MA_EXPORT &MA);

void MA_Write_Material_Blinn(unsigned int m, MA_EXPORT &MA);

void MA_Write_Material_Arnold(unsigned int m, MA_EXPORT &MA);

void MA_Write_Joint (unsigned int j, MA_EXPORT &MA);

void MA_Write_SkinCluster (const Mesh &mesh, MA_EXPORT &MA);

void MA_Write_BlendShape (const Mesh &mesh, MA_EXPORT &MA);

void MA_Write_SkeletalAnimationFile (const SkeletalAnimation &anim, string reference_path, const BlendShapeAnimation *facial = nullptr, const vector <Mesh> *targets = nullptr, const Transform *tmt = nullptr);		// File MA di un'animazione scheletrica (personaggio come riferimento)

void MA_Write_PolyPlane (unsigned int p, MA_EXPORT &MA);

void MA_Write_PolyCube (unsigned int p, MA_EXPORT &MA);

void MA_Write_BossWave (unsigned int b, MA_EXPORT &MA);

bool Export_LevelProject ();			// <LIVELLO>\<LIVELLO>.MA: scena master con i riferimenti a tutte le scene del livello

Camera MA_CalculatePerspCamera(const vector<Mesh>& meshes, const vector<Transform>& transforms, float azimuthDeg, float elevationDeg, float distanceMultiplier);