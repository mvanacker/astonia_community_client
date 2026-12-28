/*
 * Astonia 4 protocol extension, see ext.h.
 */

#include <string.h>
#include <stdint.h>
#include <SDL3/SDL.h>

#include "astonia.h"
#include "client/client.h"
#include "client/client_private.h"
#include "client/protocol.h"
#include "client/ext.h"
#include "client/intent.h"
#include "client/preconnect.h"
#include "gui/hitchance.h"
#include "gui/gui.h"

size_t ext_len(const unsigned char *buf)
{
	return 4 + (size_t)load_u16(buf + 2);
}

void ext_process(const unsigned char *buf)
{
	int sub = buf[1];
	const unsigned char *data = buf + 4;
	size_t len = (size_t)load_u16(buf + 2);

	(void)data;
	(void)len;

	switch (sub) {
	case EXT_SV_INTENT:
		intent_receive(data, len);
		break;
	case EXT_SV_HITCHANCE:
		hitchance_receive(data, len);
		break;
	case EXT_SV_ITEMIMPACT:
		hover_itemimpact_receive(data, len);
		break;
	case EXT_SV_AREA:
		preconnect_ext(data, len);
		break;
	default:
		break; // unknown sub-code: skipped by its length, a newer server may know more
	}
}

int ext_send(int sub, const void *data, size_t len)
{
	unsigned char buf[3 + EXT_CL_MAX];

	if (protocol_version < EXT_PROTOCOL || len > EXT_CL_MAX) {
		return 0;
	}
	buf[0] = CL_EXT;
	buf[1] = (unsigned char)sub;
	buf[2] = (unsigned char)len;
	if (len) {
		memcpy(buf + 3, data, len);
	}
	client_send(buf, 3 + len);
	return 1;
}
