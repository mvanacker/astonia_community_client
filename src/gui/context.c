/*
 * Part of Astonia Client (c) Daniel Brockhaus. Please read license.txt.
 *
 * Context Menu
 *
 * Displays the context menu on right click and handles mouse clicks
 * in the menu.
 *
 */

#include <time.h>
#include <SDL3/SDL.h>
#include <SDL3/SDL_keycode.h>

#include "astonia.h"
#include "gui/gui.h"
#include "gui/gui_private.h"
#include "client/client.h"
#include "game/game.h"
#include "sdl/sdl.h"
#include "modder/modder.h"
#include "gui/wasd.h"
#include "gui/actionbar.h"
#include "client/preconnect.h"

static int c_on = 0, c_x, c_y, d_y, ori_x, ori_y;
static size_t csel = -1ull, isel = -1ull, msel = -1ull;

#define MAXLINE    20
#define MAXLEN     120
#define MENUWIDTH  100
#define MENUHEIGHT (8 * 10 + 8)

struct menu {
	int linecnt;
	char line[MAXLINE][MAXLEN];
	int cmd[MAXLINE];
	int opt1[MAXLINE], opt2[MAXLINE];
};
struct menu menu;

static void update_ori(void)
{
	int x, y;
	const int mapdx_int = (int)MAPDX;

	if (msel != MAXMN) {
		x = (int)(msel % MAPDX) + ori_x - originx;
		y = (int)(msel / MAPDX) + ori_y - originy;
		if (x < 0 || x >= mapdx_int || y < 0 || y >= mapdx_int) {
			msel = MAXMN;
		} else {
			msel = (size_t)((unsigned int)x + (unsigned int)y * MAPDX);
		}
	}

	if (isel != MAXMN) {
		x = (int)(isel % MAPDX) + ori_x - originx;
		y = (int)(isel / MAPDX) + ori_y - originy;
		if (x < 0 || x >= mapdx_int || y < 0 || y >= mapdx_int) {
			isel = MAXMN;
		} else {
			isel = (size_t)((unsigned int)x + (unsigned int)y * MAPDX);
		}
	}

	if (csel != MAXMN) {
		x = (int)(csel % MAPDX) + ori_x - originx;
		y = (int)(csel / MAPDX) + ori_y - originy;
		if (x < 0 || x >= mapdx_int || y < 0 || y >= mapdx_int) {
			csel = MAXMN;
		} else {
			csel = (size_t)((unsigned int)x + (unsigned int)y * MAPDX);
		}
	}

	ori_x = originx;
	ori_y = originy;
}

static void makemenu(void)
{
	unsigned int co;
	char *name = "someone";

	update_ori();

	if (csel != MAXMN) {
		co = map[(int)csel].cn;
		if (co > 0 && co < MAXCHARS) {
			if (player[co].name[0]) {
				name = player[co].name;
			}
		} else {
			csel = MAXMN;
		}
	}

	menu.linecnt = 0;

#if 0
	if (csel!=MAPDX*MAPDY/2) {
	    sprintf(menu.line[menu.linecnt],"Walk");
	    menu.cmd[menu.linecnt]=CMD_MAP_MOVE;
	    menu.opt1[menu.linecnt]=originx-MAPDX/2+msel%MAPDX;
	    menu.opt2[menu.linecnt]=originy-MAPDY/2+msel/MAPDX;
	    menu.linecnt++;
	}
#endif

	if (isel != MAXMN) {
		if (map[(int)isel].flags & CMF_TAKE) {
			sprintf(menu.line[menu.linecnt], "Take Item");
			menu.cmd[menu.linecnt] = CMD_ITM_TAKE;
			menu.opt1[menu.linecnt] = originx - (int)(MAPDX / 2U) + (int)(isel % MAPDX);
			menu.opt2[menu.linecnt] = originy - (int)(MAPDY / 2U) + (int)(isel / MAPDX);
			menu.linecnt++;
		} else if (map[isel].flags & CMF_USE) {
			if (csprite) {
				sprintf(menu.line[menu.linecnt], "Use Item with");
			} else {
				sprintf(menu.line[menu.linecnt], "Use Item");
			}
			menu.cmd[menu.linecnt] = CMD_ITM_USE;
			menu.opt1[menu.linecnt] = originx - (int)(MAPDX / 2U) + (int)(isel % MAPDX);
			menu.opt2[menu.linecnt] = originy - (int)(MAPDY / 2U) + (int)(isel / MAPDX);
			menu.linecnt++;
		}
	}
	if (csprite && !map[msel].isprite && !map[msel].csprite) {
		sprintf(menu.line[menu.linecnt], "Drop");
		menu.cmd[menu.linecnt] = CMD_MAP_DROP;
		menu.opt1[menu.linecnt] = originx - (int)(MAPDX / 2U) + (int)(msel % MAPDX);
		menu.opt2[menu.linecnt] = originy - (int)(MAPDY / 2U) + (int)(msel / MAPDX);
		menu.linecnt++;
	}

	if (csel != MAXMN) {
		if (csprite && csel != MAPDX * MAPDY / 2U) {
			sprintf(menu.line[menu.linecnt], "Give to %s", name);
			menu.cmd[menu.linecnt] = CMD_CHR_GIVE;
			menu.opt1[menu.linecnt] = (int)map[csel].cn;
			menu.opt2[menu.linecnt] = 0;
			menu.linecnt++;
		}
		if (csel != MAPDX * MAPDY / 2U) {
			sprintf(menu.line[menu.linecnt], "Attack %s", name);
			menu.cmd[menu.linecnt] = CMD_CHR_ATTACK;
			menu.opt1[menu.linecnt] = (int)map[csel].cn;
			;
			menu.opt2[menu.linecnt] = 0;
			menu.linecnt++;
		}

		if (csel == MAPDX * MAPDY / 2U) {
			if (value[0][sv_val(V_FLASH)]) {
				sprintf(menu.line[menu.linecnt], "Cast Flash");
				menu.cmd[menu.linecnt] = CMD_CHR_CAST_K;
				menu.opt1[menu.linecnt] = 0;
				menu.opt2[menu.linecnt] = CL_FLASH;
				menu.linecnt++;
			}

			if (value[0][sv_val(V_FREEZE)]) {
				sprintf(menu.line[menu.linecnt], "Cast Freeze");
				menu.cmd[menu.linecnt] = CMD_CHR_CAST_K;
				menu.opt1[menu.linecnt] = 0;
				menu.opt2[menu.linecnt] = CL_FREEZE;
				menu.linecnt++;
			}

			if (sv_ver == 30 && value[0][V3_PULSE]) {
				sprintf(menu.line[menu.linecnt], "Cast Pulse");
				menu.cmd[menu.linecnt] = CMD_CHR_CAST_K;
				menu.opt1[menu.linecnt] = 0;
				menu.opt2[menu.linecnt] = CL_PULSE;
				menu.linecnt++;
			}

			if (value[0][sv_val(V_WARCRY)]) {
				sprintf(menu.line[menu.linecnt], "Warcry");
				menu.cmd[menu.linecnt] = CMD_CHR_CAST_K;
				menu.opt1[menu.linecnt] = 0;
				menu.opt2[menu.linecnt] = CL_WARCRY;
				menu.linecnt++;
			}

			if (value[0][sv_val(V_MAGICSHIELD)]) {
				sprintf(menu.line[menu.linecnt], "Cast Magic Shield");
				menu.cmd[menu.linecnt] = CMD_CHR_CAST_K;
				menu.opt1[menu.linecnt] = 0;
				menu.opt2[menu.linecnt] = CL_MAGICSHIELD;
				menu.linecnt++;
			}

			if (value[0][sv_val(V_HEAL)]) {
				sprintf(menu.line[menu.linecnt], "Cast Heal");
				menu.cmd[menu.linecnt] = CMD_CHR_CAST_K;
				menu.opt1[menu.linecnt] = (int)map[csel].cn;
				;
				menu.opt2[menu.linecnt] = CL_HEAL;
				menu.linecnt++;
			}

			if (value[0][sv_val(V_BLESS)]) {
				sprintf(menu.line[menu.linecnt], "Cast Bless");
				menu.cmd[menu.linecnt] = CMD_CHR_CAST_K;
				menu.opt1[menu.linecnt] = (int)map[csel].cn;
				;
				menu.opt2[menu.linecnt] = CL_BLESS;
				menu.linecnt++;
			}
		} else {
			if (value[0][sv_val(V_FIREBALL)]) {
				sprintf(menu.line[menu.linecnt], "Fireball %s", name);
				menu.cmd[menu.linecnt] = CMD_CHR_CAST_K;
				menu.opt1[menu.linecnt] = (int)map[csel].cn;
				menu.opt2[menu.linecnt] = CL_FIREBALL;
				menu.linecnt++;
			}

			if (value[0][sv_val(V_FLASH)]) {
				sprintf(menu.line[menu.linecnt], "L'ball %s", name);
				menu.cmd[menu.linecnt] = CMD_CHR_CAST_K;
				menu.opt1[menu.linecnt] = (int)map[csel].cn;
				menu.opt2[menu.linecnt] = CL_BALL;
				menu.linecnt++;
			}

			if (value[0][sv_val(V_HEAL)]) {
				sprintf(menu.line[menu.linecnt], "Heal %s", name);
				menu.cmd[menu.linecnt] = CMD_CHR_CAST_K;
				menu.opt1[menu.linecnt] = (int)map[csel].cn;
				;
				menu.opt2[menu.linecnt] = CL_HEAL;
				menu.linecnt++;
			}

			if (sv_ver == 30 && value[0][V3_BLESS]) {
				sprintf(menu.line[menu.linecnt], "Bless %s", name);
				menu.cmd[menu.linecnt] = CMD_CHR_CAST_K;
				menu.opt1[menu.linecnt] = (int)map[csel].cn;
				;
				menu.opt2[menu.linecnt] = CL_BLESS;
				menu.linecnt++;
			}
		}
	}

	sprintf(menu.line[menu.linecnt], "Examine ground");
	menu.cmd[menu.linecnt] = CMD_MAP_LOOK;
	menu.opt1[menu.linecnt] = originx - (int)(MAPDX / 2U) + (int)(msel % MAPDX);
	menu.opt2[menu.linecnt] = originy - (int)(MAPDY / 2U) + (int)(msel / MAPDX);
	menu.linecnt++;
	if (isel != MAXMN) {
		sprintf(menu.line[menu.linecnt], "Examine item");
		menu.cmd[menu.linecnt] = CMD_ITM_LOOK;
		menu.opt1[menu.linecnt] = originx - (int)(MAPDX / 2U) + (int)(isel % MAPDX);
		menu.opt2[menu.linecnt] = originy - (int)(MAPDY / 2U) + (int)(isel / MAPDX);
		menu.linecnt++;
	}
	if (csel != MAXMN) {
		sprintf(menu.line[menu.linecnt], "Inspect %s", name);
		menu.cmd[menu.linecnt] = CMD_CHR_LOOK;
		menu.opt1[menu.linecnt] = (int)map[csel].cn;
		;
		menu.opt2[menu.linecnt] = 0;
		menu.linecnt++;
	}
}

int context_open(int mx, int my)
{
	if (!(game_options & GO_CONTEXT)) {
		return 0;
	}

	csel = get_near_char(mx, my, 1);
	isel = get_near_item(mx, my, CMF_USE | CMF_TAKE, 1);
	msel = get_near_ground(mx, my);
	ori_x = originx;
	ori_y = originy;

	makemenu();
	if (menu.linecnt == 1) {
		cmd_look_map(ori_x - (int)(MAPDX / 2U) + (int)(msel % MAPDX), ori_y - (int)(MAPDY / 2U) + (int)(msel / MAPDX));
		return 1;
	}

	c_on = 1;
	c_x = mx;
	c_y = my - 10;
	d_y = 8;

	if (c_x < dotx(DOT_MTL) + 10) {
		c_x = dotx(DOT_MTL) + 10;
	}
	if (c_x > dotx(DOT_MBR) - MENUWIDTH - 10) {
		c_x = dotx(DOT_MBR) - MENUWIDTH - 10;
	}
	if (c_y < doty(DOT_MTL) + 10) {
		c_y = doty(DOT_MTL) + 10;
	}
	if (c_y > doty(DOT_MBR) - MENUHEIGHT - 10) {
		c_y = doty(DOT_MBR) - MENUHEIGHT - 10;
	}

	return 1;
}

map_index_t context_getnm(void)
{
	if (!(game_options & GO_CONTEXT)) {
		return MAXMN;
	}
	update_ori();

	if (c_on) {
		return msel;
	} else {
		return MAXMN;
	}
}

void context_stop(void)
{
	c_on = 0;
}

void context_display(int mx __attribute__((unused)), int my __attribute__((unused)))
{
	int x, y, n;

	if ((game_options & GO_CONTEXT) && c_on) {
		makemenu();

		d_y = menu.linecnt * 10 + 8;

		render_shaded_rect(c_x, c_y, c_x + MENUWIDTH, c_y + d_y, 0x0000, 95);
		x = c_x + 4;
		y = c_y + 4;

		for (n = 0; n < menu.linecnt; n++) {
			if (mousex > c_x && mousex < c_x + MENUWIDTH && mousey >= c_y + n * 10 + 4 && mousey < c_y + n * 10 + 14) {
				render_text(x, y, whitecolor, RENDER_TEXT_LEFT, menu.line[n]);
			} else {
				render_text(x, y, graycolor, RENDER_TEXT_LEFT, menu.line[n]);
			}
			y += 10;
		}
	}
}

int context_click(int mx, int my)
{
	int n;

	if ((game_options & GO_CONTEXT) && c_on) {
		c_on = 0;

		if (mx > c_x && mx < c_x + MENUWIDTH && my >= c_y && my < c_y + menu.linecnt * 10 + 8) {
			n = (my - c_y - 4) / 10;
			if (n < 0) {
				n = 0;
			}
			if (n >= menu.linecnt) {
				n = menu.linecnt - 1;
			}
			switch (menu.cmd[n]) {
			case CMD_MAP_MOVE:
				cmd_move(menu.opt1[n], menu.opt2[n]);
				break;
			case CMD_MAP_DROP:
				cmd_drop(menu.opt1[n], menu.opt2[n]);
				break;
			case CMD_MAP_LOOK:
				cmd_look_map(menu.opt1[n], menu.opt2[n]);
				break;
			case CMD_ITM_TAKE:
				cmd_take(menu.opt1[n], menu.opt2[n]);
				break;
			case CMD_ITM_USE:
				cmd_use(menu.opt1[n], menu.opt2[n]);
				break;
			case CMD_ITM_LOOK:
				cmd_look_item(menu.opt1[n], menu.opt2[n]);
				break;
			case CMD_CHR_ATTACK:
				cmd_kill((unsigned int)menu.opt1[n]);
				break;
			case CMD_CHR_GIVE:
				cmd_give((unsigned int)menu.opt1[n]);
				break;
			case CMD_CHR_LOOK:
				cmd_look_char((unsigned int)menu.opt1[n]);
				break;
			case CMD_CHR_CAST_K:
				cmd_some_spell(menu.opt2[n], 0, 0, (unsigned int)menu.opt1[n]);
				break;
			}
			return 1;
		}
	}
	return 0;
}

static int keymode = 0;

// block the next key coming UP unless any key has been pressed DOWN first
// this is to avoid registering the last letter typed before pressing enter
// as an action
static int keyupblock = 0;

int context_key(int key)
{
	if (!(game_options & GO_ACTION)) {
		return 0;
	}

	keyupblock = 0;

	if (key == '#' || key == CMD_UP || key == CMD_DOWN || key == 9 || key == '/') {
		keymode = 1;
	} else if (key == CMD_RETURN) {
		if (keymode == 1) {
			keymode = 0;
			keyupblock = 1;
			return 0;
		}
		keymode = 1;
		return 1;
	}
	if (keymode) {
		return 0;
	}

	return 1;
}

static int lcmd_override = CMD_NONE;

void context_key_reset(void)
{
	lcmd_override = CMD_NONE;
}

int context_key_click(void)
{
	if (lcmd_override != CMD_NONE) {
		return CMD_MAP_MOVE;
	}
	return CMD_NONE;
}

// Bar code each bar key (Q E R F) was pressed with, so the layer held at
// key-down counts even if Shift or Alt is let go before the key.
static int bar_down[BAR_KEYS] = {BAR_EMPTY, BAR_EMPTY, BAR_EMPTY, BAR_EMPTY};

void context_keydown(SDL_Keycode key)
{
	int k, code;

	if (!(game_options & GO_ACTION)) {
		return;
	}
	if (keymode) {
		return;
	}
	if (context_wasd_key(key)) {
		return;
	}
	if (key == 'k' && !vk_control && !vk_shift && !vk_alt) {
		actionbar_toggle_book();
		return;
	}
	if ((k = bar_key_index((int)key)) < 0 || vk_control) {
		return;
	}

	code = actionbar_code(bar_key_slot((int)key, vk_shift, vk_alt));
	if (!actionbar_usable(code)) {
		return;
	}
	bar_down[k] = code;

	// aim while the key is held: pick the nearest target under the cursor
	switch (code) {
	case ACTION_ATTACK:
		lcmd_override = CMD_CHR_ATTACK;
		break;
	case ACTION_FIREBALL:
		lcmd_override = CMD_CHR_CAST_L;
		break;
	case ACTION_LBALL:
		lcmd_override = CMD_CHR_CAST_R;
		break;
	case ACTION_BLESS:
	case ACTION_HEAL:
		lcmd_override = CMD_CHR_CAST_K;
		break;
	case ACTION_TAKEGIVE:
		lcmd_override = CMD_ITM_USE;
		break;
	case ACTION_LOOK:
		lcmd_override = CMD_ITM_LOOK;
		break;
	case 100 + ACTION_FIREBALL:
		lcmd_override = CMD_MAP_CAST_L;
		break;
	case 100 + ACTION_LBALL:
		lcmd_override = CMD_MAP_CAST_R;
		break;
	case 100 + ACTION_FLASH:
	case 100 + ACTION_FREEZE:
	case 100 + ACTION_SHIELD:
	case 100 + ACTION_BLESS:
	case 100 + ACTION_HEAL:
	case 100 + ACTION_WARCRY:
	case 100 + ACTION_PULSE:
	case 100 + ACTION_FIRERING:
		lcmd_override = CMD_SLF_CAST_K;
		break;
	}
}

int context_key_set_cmd(void)
{
	if (!(game_options & GO_ACTION)) {
		return 0;
	}
	if (keymode) {
		return 0;
	}
	if (lcmd_override == CMD_NONE) {
		return 0;
	}

	chrsel = itmsel = mapsel = MAXMN;

	switch (lcmd_override) {
	case CMD_CHR_ATTACK:
	case CMD_CHR_CAST_L:
	case CMD_CHR_CAST_R:
	case CMD_CHR_CAST_K:
		chrsel = get_near_char(mousex, mousey, 3);
		break;
	case CMD_MAP_CAST_L:
	case CMD_MAP_CAST_R:
		mapsel = get_near_ground(mousex, mousey);
		break;

	case CMD_ITM_LOOK:
	case CMD_CHR_LOOK:
	case CMD_MAP_LOOK: {
		map_index_t tmp = get_near_ex(mousex, mousey, CMF_USE | CMF_TAKE | NEAR_ITEM | NEAR_CHAR, 5);
		if (tmp != MAXMN) {
			if (map[tmp].csprite) {
				chrsel = tmp;
				lcmd_override = CMD_CHR_LOOK;
			} else {
				itmsel = tmp;
				lcmd_override = CMD_ITM_LOOK;
			}
		} else {
			mapsel = get_near_ground(mousex, mousey);
			lcmd_override = CMD_MAP_LOOK;
		}
		break;
	}
	case CMD_ITM_USE:
	case CMD_ITM_USE_WITH:
	case CMD_ITM_TAKE:
	case CMD_CHR_GIVE:
	case CMD_MAP_DROP:
		if (csprite) { // give, use with or drop
			map_index_t tmp = get_near_ex(mousex, mousey, CMF_USE | CMF_TAKE | NEAR_ITEM | NEAR_CHAR | NEAR_NOTSELF, 2);
			if (tmp != MAXMN) {
				if (map[tmp].csprite) {
					chrsel = tmp;
					lcmd_override = CMD_CHR_GIVE;
				} else {
					itmsel = tmp;
					lcmd_override = CMD_ITM_USE_WITH;
				}
			} else {
				mapsel = get_near_ground(mousex, mousey);
				lcmd_override = CMD_MAP_DROP;
			}
		} else { // take or use
			itmsel = get_near_item(mousex, mousey, CMF_TAKE | CMF_USE, 5);
			if (itmsel != MAXMN) {
				if (map[itmsel].flags & CMF_TAKE) {
					lcmd_override = CMD_ITM_TAKE;
				} else if (map[itmsel].flags & CMF_USE) {
					lcmd_override = CMD_ITM_USE;
				} else {
					itmsel = MAXMN;
				}
			}
		}
		break;
	}
	lcmd = lcmd_override;

	return 1;
}

// Map tile under the cursor, or MAXMN outside the map view.
static void cursor_targets(size_t *csel, size_t *isel, size_t *msel)
{
	if (mousex >= dotx(DOT_MTL) && mousey >= doty(DOT_MTL) && mousex < dotx(DOT_MBR) && mousey < doty(DOT_MBR)) {
		*csel = chrsel;
		*isel = itmsel;
		*msel = mapsel;
	} else {
		*csel = *isel = *msel = MAXMN;
	}
}

// Do the action with bar code `code` at what the cursor points at.
// Returns 1 if something was sent (0: no fitting target there).
int context_do_action(int code)
{
	size_t csel, isel, msel;
	int did = 0;

	if (!actionbar_usable(code)) {
		return 0;
	}
	cursor_targets(&csel, &isel, &msel);

	switch (code) {
	case ACTION_ATTACK:
		if (csel != MAXMN) {
			did = 1;
			cmd_kill(map[csel].cn);
		}
		break;
	case ACTION_FIREBALL:
		if (csel != MAXMN) {
			did = 1;
			cmd_some_spell(CL_FIREBALL, 0, 0, map[csel].cn);
		}
		break;
	case ACTION_LBALL:
		if (csel != MAXMN) {
			did = 1;
			cmd_some_spell(CL_BALL, 0, 0, map[csel].cn);
		}
		break;
	case ACTION_BLESS:
		if (csel != MAXMN) {
			did = 1;
			cmd_some_spell(CL_BLESS, 0, 0, map[csel].cn);
		}
		break;
	case ACTION_HEAL:
		if (csel != MAXMN) {
			did = 1;
			cmd_some_spell(CL_HEAL, 0, 0, map[csel].cn);
		}
		break;
	case ACTION_TAKEGIVE:
		if (csprite) {
			if (csel != MAXMN) {
				did = 1;
				cmd_give(map[csel].cn);
			} else if (isel != MAXMN && (map[isel].flags & CMF_USE)) {
				did = 1;
				cmd_use(originx - (int)(MAPDX / 2U) + (int)(isel % MAPDX),
				    originy - (int)(MAPDY / 2U) + (int)(isel / MAPDX));
			} else if (msel != MAXMN) {
				did = 1;
				cmd_drop(originx - (int)(MAPDX / 2U) + (int)(msel % MAPDX),
				    originy - (int)(MAPDY / 2U) + (int)(msel / MAPDX));
			}
		} else if (isel != MAXMN) {
			if (map[(int)isel].flags & CMF_TAKE) {
				did = 1;
				cmd_take(originx - (int)(MAPDX / 2U) + (int)(isel % MAPDX),
				    originy - (int)(MAPDY / 2U) + (int)(isel / MAPDX));
			} else if (map[isel].flags & CMF_USE) {
				did = 1;
				cmd_use(originx - (int)(MAPDX / 2U) + (int)(isel % MAPDX),
				    originy - (int)(MAPDY / 2U) + (int)(isel / MAPDX));
			}
		}
		break;
	case ACTION_LOOK:
		if (isel != MAXMN) {
			did = 1;
			cmd_look_item(
			    originx - (int)(MAPDX / 2U) + (int)(isel % MAPDX), originy - (int)(MAPDY / 2U) + (int)(isel / MAPDX));
		} else if (csel != MAXMN) {
			did = 1;
			cmd_look_char(map[csel].cn);
		} else if (msel != MAXMN) {
			did = 1;
			cmd_look_map(
			    originx - (int)(MAPDX / 2U) + (int)(msel % MAPDX), originy - (int)(MAPDY / 2U) + (int)(msel / MAPDX));
		}
		break;

	case 100 + ACTION_FIREBALL:
		if (msel != MAXMN) {
			did = 1;
			cmd_some_spell(CL_FIREBALL, originx - (int)(MAPDX / 2U) + (int)(msel % MAPDX),
			    originy - (int)(MAPDY / 2U) + (int)(msel / MAPDX), 0);
		}
		break;
	case 100 + ACTION_LBALL:
		if (msel != MAXMN) {
			did = 1;
			cmd_some_spell(CL_BALL, originx - (int)(MAPDX / 2U) + (int)(msel % MAPDX),
			    originy - (int)(MAPDY / 2U) + (int)(msel / MAPDX), 0);
		}
		break;
	case 100 + ACTION_FLASH:
		did = 1;
		cmd_some_spell(CL_FLASH, 0, 0, map[plrmn].cn);
		break;
	case 100 + ACTION_FREEZE:
		did = 1;
		cmd_some_spell(CL_FREEZE, 0, 0, map[plrmn].cn);
		break;
	case 100 + ACTION_SHIELD:
		did = 1;
		cmd_some_spell(CL_MAGICSHIELD, 0, 0, map[plrmn].cn);
		break;
	case 100 + ACTION_BLESS:
		did = 1;
		cmd_some_spell(CL_BLESS, 0, 0, map[plrmn].cn);
		break;
	case 100 + ACTION_HEAL:
		did = 1;
		cmd_some_spell(CL_HEAL, 0, 0, map[plrmn].cn);
		break;
	case 100 + ACTION_WARCRY:
		did = 1;
		cmd_some_spell(CL_WARCRY, 0, 0, map[plrmn].cn);
		break;
	case 100 + ACTION_PULSE:
		did = 1;
		cmd_some_spell(CL_PULSE, 0, 0, map[plrmn].cn);
		break;
	case 100 + ACTION_FIRERING:
		did = 1;
		cmd_some_spell(CL_FIREBALL, 0, 0, map[plrmn].cn);
		break;
	case 100 + ACTION_MAP:
		did = 1;
		minimap_toggle();
		break;
	}
	return did;
}

// Should this key press go to the action bar even with Shift or Alt held?
int context_bar_key(SDL_Keycode key)
{
	return (game_options & GO_ACTION) && !keymode && !vk_control && bar_key_index((int)key) >= 0;
}

void context_keyup(SDL_Keycode key)
{
	int k, code;

	lcmd_override = CMD_NONE;

	if (amod_keyup(key)) {
		return;
	}

	if (!(game_options & GO_ACTION)) {
		return;
	}
	if ((k = bar_key_index((int)key)) < 0) {
		return;
	}
	code = bar_down[k];
	bar_down[k] = BAR_EMPTY;

	if (keymode) {
		return;
	}
	if (keyupblock) {
		return;
	}
	if (context_wasd_key(key)) {
		return;
	}
	context_do_action(code);
}

// A mouse button (BAR_MOUSE_...) was released over the map: if a skill sits
// in its bar slot, use it there. Returns 1 if done, 0 to let the button do
// what it always did.
int context_mouse_action(int button)
{
	int code;

	if (!(game_options & GO_ACTION)) {
		return 0;
	}
	code = actionbar_code(bar_mouse_slot(button));
	if (code < 0) {
		return 0;
	}
	return context_do_action(code);
}

// WASD movement: active in action-key mode while the chat line is closed.
// Modifiers don't matter, so Shift/Alt + Q E R F can be used while walking.
static int wasd_active(void)
{
	return (game_options & GO_ACTION) && !keymode;
}

// 1 if key is one of W, A, S, D and walks now, so it must not do anything else.
int context_wasd_key(SDL_Keycode key)
{
	return (key == 'w' || key == 'a' || key == 's' || key == 'd') && wasd_active();
}

// Called once per tick: walk while W, A, S or D is held.
void context_wasd_tick(void)
{
	static struct wasd_state st;
	int w = 0, a = 0, s = 0, d = 0, tx, ty, bx, by;

	if (wasd_active()) {
		const bool *k = SDL_GetKeyboardState(NULL);
		w = k[SDL_GetScancodeFromKey('w', NULL)];
		a = k[SDL_GetScancodeFromKey('a', NULL)];
		s = k[SDL_GetScancodeFromKey('s', NULL)];
		d = k[SDL_GetScancodeFromKey('d', NULL)];
	}

	// aim from where the current step ends, so a key added mid-step turns
	// cleanly instead of first stepping back toward the old tile's line
	wasd_step_end(map[plrmn].action, map[plrmn].duration, map[plrmn].dir, originx, originy, &bx, &by);

	switch (wasd_update(&st, w, a, s, d, bx, by, &tx, &ty)) {
	case WASD_MOVE:
		preconnect_click_cancel(); // the keys steer now
		cmd_move(tx, ty);
		return;
	case WASD_STOP:
		cmd_stop();
		return;
	}
	if (st.moving) {
		return; // the keys are walking; the mouse waits
	}

	// hold-to-walk with the left mouse button over open ground
	{
		static struct hold_state hold;
		int held =
		    vk_lbut && lcmd == CMD_MAP_MOVE && mapsel != MAXMN && actionbar_code(bar_mouse_slot(BAR_MOUSE_LEFT)) < 0;

		if (held) {
			tx = originx - (int)(MAPDX / 2U) + (int)(mapsel % MAPDX);
			ty = originy - (int)(MAPDY / 2U) + (int)(mapsel / MAPDX);
		} else {
			tx = ty = 0;
		}
		if (hold_update(&hold, held, tx, ty, originx, originy)) {
			(void)preconnect_move(&tx, &ty); // held over the next area: walk to the exit, then on
			cmd_move(tx, ty);
		}
	}
}

int context_key_set(int onoff)
{
	int old;
	if (!(game_options & GO_ACTION)) {
		return 1;
	}
	old = keymode;
	keymode = onoff;
	return old;
}

int context_key_isset(void)
{
	if (!(game_options & GO_ACTION)) {
		return 1;
	}
	return keymode;
}

int context_key_enabled(void)
{
	return (game_options & GO_ACTION);
}

void context_action_enable(int onoff)
{
	action_enabled = onoff;
	dots_update();
	save_options();
}

int context_action_enabled(void)
{
	return (game_options & GO_ACTION) && action_enabled;
}
