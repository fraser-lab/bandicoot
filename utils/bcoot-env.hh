#ifndef BCOOT_ENV_HH
#define BCOOT_ENV_HH

#include <cstdlib>

// Bandicoot's environment variables are named BCOOT_*, so that a Coot
// installed alongside does not steer Bandicoot (or the reverse). For the
// variables a user sets, an unset BCOOT_X falls back to Coot's COOT_X, so
// existing setups keep working. Variables the launcher sets itself have no
// fallback: they are read with plain getenv().
inline char *bcoot_getenv(const char *name) {
   char *v = std::getenv(name);
   if (v) return v;
   if (name && name[0] == 'B') return std::getenv(name + 1); // BCOOT_X -> COOT_X
   return nullptr;
}

#endif // BCOOT_ENV_HH
