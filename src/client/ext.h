/*
 * Astonia 4 protocol extension (protocol version 4). Every new message
 * travels inside one envelope with a sub-code and its own length, matching
 * the server's src/ext.h and docs/protocol.md:
 *
 *   server -> client  SV_EXT  [41][sub][len lo][len hi][len bytes]
 *   client -> server  CL_EXT  [42][sub][len][len bytes]   (len <= EXT_CL_MAX)
 */

#ifndef CLIENT_EXT_H
#define CLIENT_EXT_H

#include <stddef.h>

#define EXT_PROTOCOL 4
#define EXT_CL_MAX   250

// server -> client sub-codes (keep in step with the server's ext.h)
#define EXT_SV_HITCHANCE  1
#define EXT_SV_INTENT     2
#define EXT_SV_ITEMIMPACT 3
#define EXT_SV_AREA       4

// client -> server sub-codes
#define EXT_CL_HITCHANCE  1
#define EXT_CL_ITEMIMPACT 2
#define EXT_CL_CHARS      21 // u16: how many character numbers we have room for

// Length of the SV_EXT message at buf (with its 4-byte header).
size_t ext_len(const unsigned char *buf);

// Handle one SV_EXT message (buf points at the SV_EXT byte).
void ext_process(const unsigned char *buf);

// Send a CL_EXT message; does nothing if the server speaks below protocol 4.
// Returns 1 if sent.
int ext_send(int sub, const void *data, size_t len);

#endif
