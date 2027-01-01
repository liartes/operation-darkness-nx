// opdarkness - le paquet de shaders que la console se fait (deko3d_glsl.bin, à côté du .nro) : la version 2 de la base, celle de son
// installateur en ligne (banjo_renut_deko3d.cpp, OpenInstalled) : la table des shaders (shader_cache.h) et le GLSL de chacun, une trame
// zstd. Avec un dictionnaire (ici quelques octets sans effet), la base lit le fichier entier en mémoire au démarrage (~2 Mo) : aucune
// lecture de la carte pendant la partie.
#pragma once

#include <cstdint>
#include <filesystem>
#include <string>
#include <vector>

#include "od_xenosrecomp_renut.h"

namespace opdarkness::paquet {

struct Element {
  uint64_t empreinte = 0;
  bool pixel = false;
  uint32_t booleens[8] = {};          // les constantes 1000 à 1255 que le texte déclare
  xenosrecomp_renut::Shader fiche;    // sans le HLSL
  uint32_t taille = 0;                // du texte
  std::vector<uint8_t> trame;
};

// Les constantes booléennes d'un texte (« #define SPIRV_CROSS_CONSTANT_ID_<1000 à 1255> »).
void Booleens(const std::string& glsl, uint32_t masque[8]);

// `fiche` : son HLSL est vidé. Faux si zstd échoue.
bool Faire(uint64_t empreinte, const xenosrecomp_renut::Shader& fiche, const std::string& glsl, Element& e);

// Faux : absent, abîmé, ou d'une autre marque.
bool Lire(const std::filesystem::path& chemin, std::vector<Element>& elements);

// Trie `elements`, écrit <chemin>.tmp puis le met à la place : un fichier coupé (console éteinte) n'est jamais lu.
bool Ecrire(const std::filesystem::path& chemin, std::vector<Element>& elements, size_t* octets = nullptr);

}  // namespace opdarkness::paquet
