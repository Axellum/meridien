// Banc d'essai du « flash blanc » de la 7B (docs/depannage.md) : fait tourner sur la carte, en rafales et SANS réseau, chacun des
// calculs d'une poignée de main TLS (vérification des chaînes de Vigie et du géocodage, ECDSA P-384 et P-256, RSA-4096, ECDH
// P-256 et X25519, AES-GCM, SHA-256), plus une vraie requête HTTPS en boucle et un calcul sans chiffrement (témoin). Piloté depuis
// la console série du PC pendant qu'on regarde la dalle. Binaire de mesure seulement (-DMERIDIEN_BANC_TLS=ON), jamais le normal.
#pragma once

namespace ecran {

// Reconnaît « tls_liste », « tls_stop » et les essais « tls_<nom> » (voir banc_tls.cpp) et lance l'essai dans une tâche à part
// (un seul à la fois). Rend vrai si la ligne était l'une d'elles.
bool banc_tls_lancer(const char *ligne);

} // namespace ecran
