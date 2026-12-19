/* One Off Doom: FixedMul's table (fxtab.c). */
#ifndef OO_FXTAB_H
#define OO_FXTAB_H
/* Reads FXTAB.BIN from path into eight banks for fixed.s: NULL if done, else why not, in why (OO_WHY bytes: the
 * caller's, as the data bank has no room to spare). */
#define OO_WHY	96
const char* OO_FixedLoad (const char* path, char* why);
#endif
