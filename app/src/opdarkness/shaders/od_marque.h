// opdarkness - la marque du paquet de shaders fait par la console (deko3d_glsl.bin) : quel texte la chaîne de traduction rend.
// À changer avec tout ce qui change ce texte (XenosRecomp, préparation, passes, retouches : tools/od_chaine_verif.py) ou les shaders
// trouvés dans les fichiers du jeu (021 : 201 au lieu de 166 ; 022 : réduction 4x4 en 4 lectures ; 023 : rawvin de la base 172efc30) : le moteur
// (banjo_renut_deko3d.cpp, OpenInstalled) ne lit qu'un paquet de cette marque, et le démarrage refait les autres.
#pragma once

namespace opdarkness {

inline constexpr char kMarquePaquet[16] = "opdark-glsl-023";  // 15 caractères et le zéro

}  // namespace opdarkness
