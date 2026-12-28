/*
 * Hit chance on hover (Astonia 4): asks the server about the hovered
 * character and draws a placeholder label under the mouse. Logic in
 * hitchance.c.
 */
#include <stdint.h>
#include <SDL3/SDL.h>

#include "astonia.h"
#include "gui/gui.h"
#include "gui/gui_private.h"
#include "game/game.h"
#include "client/client.h"
#include "client/ext.h"
#include "gui/hitchance.h"

static struct hitchance_asker asker;
static int hover_cn;
static uint64_t hover_since;

void hitchance_receive(const unsigned char *data, size_t len)
{
	struct hitchance_info info;

	if (hitchance_parse(data, len, &info)) {
		hitchance_store(&info);
	}
}

void hitchance_frame(void)
{
	const struct hitchance_info *info;
	char line[120];
	uint64_t now = SDL_GetTicks();
	int cn = 0;

	if (protocol_version < EXT_PROTOCOL || sockstate != 4) {
		hover_cn = 0;
		return;
	}
	if (chrsel != MAXMN && (int)chrsel != plrmn && map[chrsel].csprite) {
		cn = (int)map[chrsel].cn;
	}
	if (cn != hover_cn) {
		hover_cn = cn;
		hover_since = now;
	}
	if (!cn) {
		return;
	}

	if (hitchance_should_ask(&asker, cn, now)) {
		unsigned char req[2] = {(unsigned char)(cn & 255), (unsigned char)(cn >> 8)};
		ext_send(EXT_CL_HITCHANCE, req, sizeof(req));
	}

	info = hitchance_lookup(cn);
	if (!hitchance_label(info, line, sizeof(line))) {
		return;
	}
	render_text(mousex, mousey + 20, whitecolor, RENDER_TEXT_FRAMED | RENDER_ALIGN_CENTER, line);
	if (now - hover_since >= HITCHANCE_DETAIL_MS && hitchance_detail(info, line, sizeof(line))) {
		render_text(
		    mousex, mousey + 32, lightgraycolor, RENDER_TEXT_SMALL | RENDER_TEXT_FRAMED | RENDER_ALIGN_CENTER, line);
	}
}
