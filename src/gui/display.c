/*
 * Part of Astonia Client (c) Daniel Brockhaus. Please read license.txt.
 *
 * Display Windows
 *
 * Equipment, inventory, text, ... windows.
 */

#include <stdint.h>
#include <string.h>
#include <stdio.h>
#include <ctype.h>

#include "astonia.h"
#include "gui/gui.h"
#include "gui/gui_private.h"
#include "gui/wasd.h"
#include "gui/actionbar.h"
#include "sdl/sdl.h"
#include "game/game.h"
#include "client/client.h"
#include "modder/modder.h"

char tutor_text[1024] = {""};
int show_tutor = 0;

int __textdisplay_sy;

static void dx_drawtext_gold(int x, int y, unsigned short int color, int amount)
{
	if (amount > 99) {
		render_text_fmt(x, y, color, RENDER_ALIGN_CENTER | RENDER_TEXT_FRAMED | RENDER_TEXT_SMALL, "%d.%02dG",
		    amount / 100, amount % 100);
	} else {
		render_text_fmt(x, y, color, RENDER_ALIGN_CENTER | RENDER_TEXT_FRAMED | RENDER_TEXT_SMALL, "%ds", amount);
	}
}

int gear_lock = 0;

void display_wear_lock(void)
{
	gear_lock = 1 - gear_lock;
	save_options();
}

void display_wear(void)
{
	int b;
	unsigned int sprite;
	unsigned short c1, c2, c3, shine;
	unsigned char scale, cr, cg, cb, light, sat;
	RenderFX fx;

	for (b = BUT_WEA_BEG; b <= BUT_WEA_END; b++) {
		int i = b - BUT_WEA_BEG;
		int x = butx(b);
		int y = buty(b);
		int yt = y + 23;

		render_sprite(opt_sprite(SPR_ITPAD), x, y, RENDERFX_NORMAL_LIGHT, RENDER_ALIGN_CENTER);
		if (i == weasel) {
			render_sprite(opt_sprite(SPR_ITSEL), x, y, RENDERFX_NORMAL_LIGHT, RENDER_ALIGN_CENTER);
		}
		if (item[weatab[i]]) {
			bzero(&fx, sizeof(fx));

			sprite =
			    trans_asprite(0, item[weatab[i]], tick, &scale, &cr, &cg, &cb, &light, &sat, &c1, &c2, &c3, &shine);
			fx.sprite = sprite;
			fx.c1 = c1;
			fx.c2 = c2;
			fx.c3 = c3;
			fx.cr = (char)cr;
			fx.cg = (char)cg;
			fx.cb = (char)cb;
			fx.clight = (char)light;
			fx.sat = (char)sat;
			fx.shine = shine;
			fx.scale = scale;
			fx.sink = 0;
			fx.align = RENDER_ALIGN_CENTER;
			fx.ml = fx.ll = fx.rl = fx.ul = fx.dl = i == weasel ? FX_ITEMBRIGHT : FX_ITEMLIGHT;

			render_sprite_fx(&fx, x, y);
		}

		if (butsel >= BUT_WEA_BEG && butsel <= BUT_WEA_END && !vk_item && capbut == -1) {
			render_text(x, yt, textcolor, RENDER_ALIGN_CENTER | RENDER_TEXT_SMALL | RENDER_TEXT_FRAMED, weaname[i]);
		}

		if ((cflags & IF_WNRRING) && i == 0) {
			render_text(x, yt, whitecolor, RENDER_ALIGN_CENTER | RENDER_TEXT_SMALL | RENDER_TEXT_FRAMED, weaname[i]);
		}
		if ((cflags & IF_WNRHAND) && i == 1) {
			render_text(x, yt, whitecolor, RENDER_ALIGN_CENTER | RENDER_TEXT_SMALL | RENDER_TEXT_FRAMED, weaname[i]);
		}
		if ((cflags & IF_WNLHAND) && i == 2 && !(cflags & IF_WNTWOHANDED)) {
			render_text(x, yt, whitecolor, RENDER_ALIGN_CENTER | RENDER_TEXT_SMALL | RENDER_TEXT_FRAMED, weaname[i]);
		}
		if ((cflags & IF_WNTWOHANDED) && i == 2) {
			render_text(x, yt, redcolor, RENDER_ALIGN_CENTER | RENDER_TEXT_SMALL | RENDER_TEXT_FRAMED, weaname[i]);
		}
		if ((cflags & IF_WNLRING) && i == 3) {
			render_text(x, yt, whitecolor, RENDER_ALIGN_CENTER | RENDER_TEXT_SMALL | RENDER_TEXT_FRAMED, weaname[i]);
		}
		if ((cflags & IF_WNNECK) && i == 4) {
			render_text(x, yt, whitecolor, RENDER_ALIGN_CENTER | RENDER_TEXT_SMALL | RENDER_TEXT_FRAMED, weaname[i]);
		}
		if ((cflags & IF_WNHEAD) && i == 5) {
			render_text(x, yt, whitecolor, RENDER_ALIGN_CENTER | RENDER_TEXT_SMALL | RENDER_TEXT_FRAMED, weaname[i]);
		}
		if ((cflags & IF_WNCLOAK) && i == 6) {
			render_text(x, yt, whitecolor, RENDER_ALIGN_CENTER | RENDER_TEXT_SMALL | RENDER_TEXT_FRAMED, weaname[i]);
		}
		if ((cflags & IF_WNBODY) && i == 7) {
			render_text(x, yt, whitecolor, RENDER_ALIGN_CENTER | RENDER_TEXT_SMALL | RENDER_TEXT_FRAMED, weaname[i]);
		}
		if ((cflags & IF_WNBELT) && i == 8) {
			render_text(x, yt, whitecolor, RENDER_ALIGN_CENTER | RENDER_TEXT_SMALL | RENDER_TEXT_FRAMED, weaname[i]);
		}
		if ((cflags & IF_WNARMS) && i == 9) {
			render_text(x, yt, whitecolor, RENDER_ALIGN_CENTER | RENDER_TEXT_SMALL | RENDER_TEXT_FRAMED, weaname[i]);
		}
		if ((cflags & IF_WNLEGS) && i == 10) {
			render_text(x, yt, whitecolor, RENDER_ALIGN_CENTER | RENDER_TEXT_SMALL | RENDER_TEXT_FRAMED, weaname[i]);
		}
		if ((cflags & IF_WNFEET) && i == 11) {
			render_text(x, yt, whitecolor, RENDER_ALIGN_CENTER | RENDER_TEXT_SMALL | RENDER_TEXT_FRAMED, weaname[i]);
		}

		if (i == 2 && item[weatab[1]] && (item_flags[weatab[1]] & IF_WNTWOHANDED)) {
			render_sprite(5, x, y, RENDERFX_NORMAL_LIGHT, RENDER_ALIGN_CENTER);
		}

		if (con_cnt && con_type == 2 && itemprice[weatab[i]]) {
			dx_drawtext_gold(x, y + 12, textcolor, (int)itemprice[weatab[i]]);
		}
	}

	dx_copysprite_emerald(butx(BUT_WEA_LCK), buty(BUT_WEA_LCK), 2 - gear_lock, 2);
	render_text(butx(BUT_WEA_LCK) + 6, buty(BUT_WEA_LCK) - 4, textcolor, RENDER_TEXT_SMALL | RENDER_TEXT_FRAMED,
	    gear_lock ? "Gear locked" : "Gear free");
}

void display_look(void)
{
	int b;
	unsigned int sprite;
	unsigned short c1, c2, c3, shine;
	unsigned char scale, cr, cg, cb, light, sat;
	RenderFX fx;

	render_sprite(opt_sprite(994), dotx(DOT_LOK), doty(DOT_LOK), RENDERFX_NORMAL_LIGHT, RENDER_ALIGN_NORMAL);

	for (b = BUT_WEA_BEG; b <= BUT_WEA_END; b++) {
		int i = b - BUT_WEA_BEG;
		int x = dotx(DOT_LOK) + but[b].x - dotx(DOT_WEA) + 30;
		int y = doty(DOT_LOK) + 20;

		render_sprite(opt_sprite(SPR_ITPAD), x, y, RENDERFX_NORMAL_LIGHT, RENDER_ALIGN_CENTER);
		if (lookinv[weatab[i]]) {
			bzero(&fx, sizeof(fx));

			sprite =
			    trans_asprite(0, lookinv[weatab[i]], tick, &scale, &cr, &cg, &cb, &light, &sat, &c1, &c2, &c3, &shine);
			fx.sprite = sprite;
			fx.c1 = c1;
			fx.c2 = c2;
			fx.c3 = c3;
			fx.shine = shine;
			fx.cr = (char)cr;
			fx.cg = (char)cg;
			fx.cb = (char)cb;
			fx.clight = (char)light;
			fx.sat = (char)sat;
			fx.scale = scale;
			fx.sink = 0;
			fx.align = RENDER_ALIGN_CENTER;
			fx.ml = fx.ll = fx.rl = fx.ul = fx.dl = FX_ITEMLIGHT;
			render_sprite_fx(&fx, x, y);
		}
	}
	render_text(dotx(DOT_LOK) + 70, doty(DOT_LOK) + 50, 0xffff, RENDER_TEXT_LEFT, look_name);
	render_text_break(dotx(DOT_LOK) + 70, doty(DOT_LOK) + 60, dotx(DOT_LOK) + 270, 0xffff, RENDER_TEXT_LEFT, look_desc);

	{
		static int look_anim = 4, look_step = 0, look_dir = 0;
		int l_csprite, l_scale, l_cr, l_cg, l_cb, l_light, l_sat, l_c1, l_c2, l_c3, l_shine;

		bzero(&fx, sizeof(fx));

		l_csprite = trans_charno(
		    (int)looksprite, &l_scale, &l_cr, &l_cg, &l_cb, &l_light, &l_sat, &l_c1, &l_c2, &l_c3, &l_shine, (int)tick);

		fx.sprite = (unsigned int)get_player_sprite(l_csprite, look_dir, look_anim, look_step, 16, (int)(uint32_t)tick);
		look_step++;
		if (look_step == 16) {
			look_step = 0;
			look_anim++;
			if (look_anim > 6) {
				look_anim = 4;
				look_dir += 2;
				if (look_dir > 7) {
					look_dir = 0;
				}
			}
		}
		fx.scale = (unsigned char)l_scale;
		fx.shine = (unsigned short)l_shine;
		fx.cr = (char)l_cr;
		fx.cg = (char)l_cg;
		fx.cb = (char)l_cb;
		fx.clight = (char)l_light;
		fx.sat = (char)l_sat;

		if ((int)looksprite < 120 || amod_is_playersprite((int)looksprite)) {
			fx.c1 = (unsigned short)lookc1;
			fx.c2 = (unsigned short)lookc2;
			fx.c3 = (unsigned short)lookc3;
		} else {
			fx.c1 = (unsigned short)l_c1;
			fx.c2 = (unsigned short)l_c2;
			fx.c3 = (unsigned short)l_c3;
		}
		fx.sink = 0;
		fx.align = RENDER_ALIGN_OFFSET;
		fx.ml = fx.ll = fx.rl = fx.ul = fx.dl = FX_ITEMLIGHT;
		render_sprite_fx(&fx, dotx(DOT_LOK) + 40, doty(DOT_LOK) + 110);
	}
}

void display_inventory(void)
{
	int b;
	static char *fstr[4] = {"F1", "F2", "F3", "F4"};
	unsigned int sprite;
	unsigned short c1, c2, c3, shine;
	unsigned char scale, cr, cg, cb, light, sat;
	RenderFX fx;

	// fkey[0]=fkey[1]=fkey[2]=fkey[3]=0;

	for (b = BUT_INV_BEG; b <= BUT_INV_END; b++) {
		int i = 30 + invoff * INVDX + b - BUT_INV_BEG;
		int c = (i - 2) % 4;
		int x = butx(b);
		int y = buty(b);
		if (y > doty(DOT_IN2) - 20) {
			break;
		}
		int yt = y + 12;

		render_sprite(opt_sprite(SPR_ITPAD), x, y, RENDERFX_NORMAL_LIGHT, RENDER_ALIGN_CENTER);
		if (i == invsel) {
			render_sprite(opt_sprite(SPR_ITSEL), x, y, RENDERFX_NORMAL_LIGHT, RENDER_ALIGN_CENTER);
		}
		if (item[i]) {
			bzero(&fx, sizeof(fx));

			sprite = trans_asprite(0, item[i], tick, &scale, &cr, &cg, &cb, &light, &sat, &c1, &c2, &c3, &shine);
			fx.sprite = sprite;
			fx.shine = shine;
			fx.c1 = c1;
			fx.c2 = c2;
			fx.c3 = c3;
			fx.cr = (char)cr;
			fx.cg = (char)cg;
			fx.cb = (char)cb;
			fx.clight = (char)light;
			fx.sat = (char)sat;
			fx.scale = scale;
			fx.sink = 0;
			fx.align = RENDER_ALIGN_CENTER;
			fx.ml = fx.ll = fx.rl = fx.ul = fx.dl = (i == invsel) ? FX_ITEMBRIGHT : FX_ITEMLIGHT;
			render_sprite_fx(&fx, x, y);
			if ((sprite = (unsigned int)additional_sprite((unsigned int)item[i], (int)tick)) != 0U) {
				fx.sprite = sprite;
				render_sprite_fx(&fx, x, y);
			}
		}
		if (fkeyitem[c] == i) {
			render_text(x, y - 18, textcolor, RENDER_TEXT_SMALL | RENDER_ALIGN_CENTER | RENDER_TEXT_FRAMED, fstr[c]);
		}
		if (con_cnt && con_type == 2 && itemprice[i]) {
			dx_drawtext_gold(x, yt, textcolor, (int)itemprice[i]);
		}
	}
}

void display_container(void)
{
	int b;
	unsigned int sprite;
	unsigned short c1, c2, c3, shine;
	unsigned char scale, cr, cg, cb, light, sat;
	RenderFX fx;

	render_sprite(
	    opt_sprite(SPR_TEXTF), dot[DOT_CON].x - 20, dot[DOT_CON].y - 55, RENDERFX_NORMAL_LIGHT, RENDER_ALIGN_NORMAL);
	if (con_type == 1) {
		render_text(dot[DOT_CON].x, dot[DOT_CON].y - 50 + 2, textcolor, RENDER_TEXT_LEFT | RENDER_TEXT_LARGE, con_name);
	} else {
		render_text_fmt(dot[DOT_CON].x, dot[DOT_CON].y - 50 + 2, textcolor, RENDER_TEXT_LEFT | RENDER_TEXT_LARGE,
		    "%s's Shop", con_name);
	}

	for (b = BUT_CON_BEG; b <= BUT_CON_END; b++) {
		int i = conoff * CONDX + b - BUT_CON_BEG;
		int x = butx(b);
		int y = buty(b);
		int yt = y + 12;
		unsigned short int color;

		render_sprite(opt_sprite(SPR_ITPAD), x, y, RENDERFX_NORMAL_LIGHT, RENDER_ALIGN_CENTER);
		if (i == consel) {
			render_sprite(opt_sprite(SPR_ITSEL), x, y, RENDERFX_NORMAL_LIGHT, RENDER_ALIGN_CENTER);
		}
		if (i >= con_cnt) {
			continue;
		}
		if (container[i]) {
			bzero(&fx, sizeof(fx));

			sprite = trans_asprite(0, container[i], tick, &scale, &cr, &cg, &cb, &light, &sat, &c1, &c2, &c3, &shine);
			fx.sprite = sprite;
			fx.shine = shine;
			fx.c1 = c1;
			fx.c2 = c2;
			fx.c3 = c3;
			fx.cr = (char)cr;
			fx.cg = (char)cg;
			fx.cb = (char)cb;
			fx.clight = (char)light;
			fx.sat = (char)sat;
			fx.scale = scale;
			fx.sink = 0;
			fx.align = RENDER_ALIGN_CENTER;
			fx.ml = fx.ll = fx.rl = fx.ul = fx.dl = i == consel ? FX_ITEMBRIGHT : FX_ITEMLIGHT;
			render_sprite_fx(&fx, x, y);
		}

		if (con_type == 2 && price[i]) {
			if (price[i] > gold && i != consel) {
				color = darkredcolor;
			} else if (price[i] > gold && i == consel) {
				color = redcolor;
			} else if (i == consel) {
				color = whitecolor;
			} else {
				color = textcolor;
			}

			dx_drawtext_gold(x, yt, color, (int)price[i]);
		}
	}
}

void display_gold(void)
{
	int x, y;

	x = but[BUT_GLD].x;
	y = but[BUT_GLD].y;

	if (!(game_options & GO_SMALLBOT)) {
		render_sprite(SPR_GOLD_BEG + 7, x, y - 10,
		    lcmd == CMD_TAKE_GOLD || lcmd == CMD_DROP_GOLD ? RENDERFX_BRIGHT : RENDERFX_NORMAL_LIGHT,
		    RENDER_ALIGN_CENTER);
	}

	if (capbut == BUT_GLD) {
		dx_drawtext_gold(x, y - 10, textcolor, (int)takegold);
		dx_drawtext_gold(x, y + 2, textcolor, (int)(gold - takegold));
	} else {
		dx_drawtext_gold(x, y + 2, textcolor, (int)gold);
	}
}

void display_citem(void)
{
	int x, y;
	unsigned int sprite;
	unsigned short c1, c2, c3, shine;
	unsigned char scale, cr, cg, cb, light, sat;
	RenderFX fx;

	// trashcan
	if (vk_item || csprite) {
		x = but[BUT_JNK].x;
		y = but[BUT_JNK].y;
		render_sprite(25, x, y, lcmd == CMD_JUNK_ITEM ? RENDERFX_BRIGHT : RENDERFX_NORMAL_LIGHT, RENDER_ALIGN_CENTER);
	}

	// citem
	if (!csprite) {
		return;
	}

	if (capbut == -1) {
		x = mousex;
		y = mousey;
	} else {
		return;
	}

	if (x < 0 || y >= XRES) {
		return;
	}
	if (y < 0 || y >= YRES) {
		return;
	}

	bzero(&fx, sizeof(fx));

	sprite = trans_asprite(0, csprite, tick, &scale, &cr, &cg, &cb, &light, &sat, &c1, &c2, &c3, &shine);
	fx.sprite = sprite;
	fx.shine = shine;
	fx.c1 = c1;
	fx.c2 = c2;
	fx.c3 = c3;
	fx.cr = (char)cr;
	fx.cg = (char)cg;
	fx.cb = (char)cb;
	fx.clight = (char)light;
	fx.sat = (char)sat;
	fx.scale = scale;
	fx.sink = 0;
	fx.align = RENDER_ALIGN_CENTER;
	fx.ml = fx.ll = fx.rl = fx.ul = fx.dl = FX_ITEMLIGHT;
	render_push_clip();
	render_more_clip(0, 0, XRES, YRES);
	render_sprite_fx(&fx, x, y);
	if ((sprite = (unsigned int)additional_sprite((unsigned int)csprite, (int)tick)) != 0U) {
		fx.sprite = sprite;
		render_sprite_fx(&fx, x, y);
	}

	if (cprice) {
		dx_drawtext_gold(x, y + 5 + 12, textcolor, (int)cprice);
	}
	render_pop_clip();
}

void display_scrollbars(void)
{
	render_sprite(SPR_SCRUP, but[BUT_SCL_UP].x, but[BUT_SCL_UP].y, butsel == BUT_SCL_UP ? FX_ITEMBRIGHT : FX_ITEMLIGHT,
	    RENDER_ALIGN_OFFSET);
	render_sprite(SPR_SCRLT, but[BUT_SCL_TR].x, but[BUT_SCL_TR].y, butsel == BUT_SCL_TR ? FX_ITEMBRIGHT : FX_ITEMLIGHT,
	    RENDER_ALIGN_OFFSET);
	render_sprite(SPR_SCRDW, but[BUT_SCL_DW].x, but[BUT_SCL_DW].y, butsel == BUT_SCL_DW ? FX_ITEMBRIGHT : FX_ITEMLIGHT,
	    RENDER_ALIGN_OFFSET);

	render_sprite(SPR_SCRUP, but[BUT_SCR_UP].x, but[BUT_SCR_UP].y, butsel == BUT_SCR_UP ? FX_ITEMBRIGHT : FX_ITEMLIGHT,
	    RENDER_ALIGN_OFFSET);
	render_sprite(SPR_SCRRT, but[BUT_SCR_TR].x, but[BUT_SCR_TR].y, butsel == BUT_SCR_TR ? FX_ITEMBRIGHT : FX_ITEMLIGHT,
	    RENDER_ALIGN_OFFSET);
	render_sprite(SPR_SCRDW, but[BUT_SCR_DW].x, but[BUT_SCR_DW].y, butsel == BUT_SCR_DW ? FX_ITEMBRIGHT : FX_ITEMLIGHT,
	    RENDER_ALIGN_OFFSET);
}

void display_skill(void)
{
	int b;
	char buf[256];
	int cn = (int)map[MAPDX * MAPDY / 2].cn;

	for (b = BUT_SKL_BEG; b <= BUT_SKL_END; b++) {
		int i = skloff + b - BUT_SKL_BEG;
		int x = butx(b);
		int y = buty(b);
		int yt = y - 4;
		int bsx = x + 10;
		int bex = x + SKLWIDTH;
		int bsy = y + 4;
		int barsize;

		if (y + 4 > doty(DOT_SK2)) {
			continue;
		}

		if (i >= skltab_cnt) {
			continue;
		}

		if (!(but[b].flags & BUTF_NOHIT)) {
			if (i == sklsel) {
				dx_copysprite_emerald(x, y, 4, 2);
			} else {
				dx_copysprite_emerald(x, y, 4, 1);
			}
		} else if (skltab[i].button) {
			dx_copysprite_emerald(x, y, 1, 0);
		}

		if (skltab[i].v == STV_EMPTYLINE) {
			continue;
		}

		if (skltab[i].v == STV_JUSTAVALUE) {
			render_text(bsx, yt, textcolor, RENDER_TEXT_LARGE | RENDER_TEXT_LEFT, skltab[i].name);
			render_text_fmt(bex, yt, textcolor, RENDER_TEXT_LARGE | RENDER_TEXT_RIGHT, "%d", skltab[i].curr);
			continue;
		}

		if (skltab[i].button) {
			barsize = skltab[i].barsize;
		} else {
			barsize = 0;
		}
		if (barsize > 0) {
			render_rect(bsx, bsy, bsx + barsize, bsy + 1, bluecolor);
		} else if (barsize < 0) {
			render_rect(bsx, bsy, bex + barsize, bsy + 1, redcolor);
		}

		int done = 0;
		if (sv_ver == 35) {
			switch (skltab[i].v) {
			case V35_OFFENSE:
			case V35_DEFENSE:
				sprintf(buf, "%d", skltab[i].curr + rage / 4);
				done = 1;
				break;

			case V35_IMMUNITY:
				sprintf(buf, "%2d/%2d", skltab[i].base, skltab[i].curr + rage / 4);
				done = 1;
				break;
			case V35_WEAPON:
				sprintf(buf, "%.2f", skltab[i].curr / 20.0);
				done = 1;
				break;
			}
		} else {
			switch (skltab[i].v) {
			case V3_WEAPON:
				sprintf(buf, "%d", skltab[i].curr);
				done = 1;
				break;
			}
		}

		if (!done) {
			switch (v_val(skltab[i].v)) {
			case V_SPEED:
			case V_LIGHT:
			case V_COLD:
				sprintf(buf, "%d", skltab[i].curr);
				break;

			case V_ARMOR:
				sprintf(buf, "%.2f", skltab[i].curr / 20.0);
				break;
			case V_MANA:
				sprintf(buf, "%d/%2d/%2d", mana, skltab[i].base, skltab[i].curr);
				break;
			case V_HP:
				if (lifeshield) {
					sprintf(buf, "%d+%d/%2d/%2d", hp, lifeshield, skltab[i].base, skltab[i].curr);
				} else {
					sprintf(buf, "%d/%2d/%2d", hp, skltab[i].base, skltab[i].curr);
				}
				break;
			case V_ENDURANCE:
				sprintf(buf, "%d/%2d/%2d", endurance, skltab[i].base, skltab[i].curr);
				break;
			default:
				if (!amod_display_skill_line(skltab[i].v, skltab[i].base, skltab[i].curr, cn, buf)) {
					if (skltab[i].v >= V_PROFBASE) {
						sprintf(buf, "%d", skltab[i].base);
					} else {
						sprintf(buf, "%2d/%2d", skltab[i].base, skltab[i].curr);
					}
				}
				break;
				;
			}
		}

		render_text(bsx, yt, textcolor, RENDER_TEXT_LARGE | RENDER_TEXT_LEFT, skltab[i].name);
		render_text(bex, yt, textcolor, RENDER_TEXT_LARGE | RENDER_TEXT_RIGHT, buf);
	}
}

void display_keys(void)
{
	int i, x, u;
	char buf[256];
	unsigned short int col;

	for (u = i = 0; i < max_keytab; i++) {
		if ((keytab[i].vk_item && !vk_item) || (!keytab[i].vk_item && vk_item)) {
			continue;
		}
		if ((keytab[i].vk_char && !vk_char) || (!keytab[i].vk_char && vk_char)) {
			continue;
		}
		if ((keytab[i].vk_spell && !vk_spell) || (!keytab[i].vk_spell && vk_spell)) {
			continue;
		}

		if (keytab[i].usetime > now - 300) {
			col = bluecolor;
		} else {
			col = textcolor;
		}

		x = 10 + u++ * ((XRES - 20) / 10);

		if (keytab[i].skill == -1) {
			continue;
		}
		if (!value[0][keytab[i].skill]) {
			continue;
		}

		if (keytab[i].userdef) {
			sprintf(buf, "%c/%c %s", keytab[i].keycode, keytab[i].userdef, keytab[i].name);
		} else {
			sprintf(buf, "%c %s", keytab[i].keycode, keytab[i].name);
		}

		render_text(
		    dotx(DOT_BOT) + x, doty(DOT_BOT) - 6, col, RENDER_TEXT_LEFT | RENDER_TEXT_SMALL | RENDER_TEXT_FRAMED, buf);
	}
}

void display_tutor(void)
{
	int mx = dotx(DOT_TUT) + 406, my = doty(DOT_TUT) + 80;
	char buf[80];

	if (!show_tutor) {
		return;
	}

	render_rect(dotx(DOT_TUT), doty(DOT_TUT), dotx(DOT_TUT) + 410, doty(DOT_TUT) + 90, IRGB(24, 22, 16));

	render_line(dotx(DOT_TUT), doty(DOT_TUT), dotx(DOT_TUT) + 410, doty(DOT_TUT), IRGB(12, 10, 4));
	render_line(dotx(DOT_TUT) + 410, doty(DOT_TUT), dotx(DOT_TUT) + 410, doty(DOT_TUT) + 90, IRGB(12, 10, 4));
	render_line(dotx(DOT_TUT), doty(DOT_TUT) + 90, dotx(DOT_TUT) + 410, doty(DOT_TUT) + 90, IRGB(12, 10, 4));
	render_line(dotx(DOT_TUT), doty(DOT_TUT), dotx(DOT_TUT), doty(DOT_TUT) + 90, IRGB(12, 10, 4));

	int x = dotx(DOT_TUT) + 6;
	int y = doty(DOT_TUT) + 4;
	const char *ptr = tutor_text;
	while (*ptr) {
		while (*ptr == ' ') {
			ptr++;
		}
		while (*ptr == '$') {
			ptr++;
			x = dotx(DOT_TUT) + 6;
			y += 10;
			if (y >= my) {
				break;
			}
		}
		while (*ptr == ' ') {
			ptr++;
		}
		int n = 0;
		while (*ptr && *ptr != ' ' && *ptr != '$' && n < 79) {
			buf[n++] = *ptr++;
		}
		buf[n] = 0;
		if (x + render_text_length(RENDER_TEXT_LEFT | RENDER_TEXT_LARGE, buf) >= mx) {
			x = dotx(DOT_TUT) + 6;
			y += 10;
			if (y >= my) {
				break;
			}
		}
		x = render_text(x, y, IRGB(12, 10, 4), RENDER_TEXT_LEFT | RENDER_TEXT_LARGE, buf) + 3;
	}
}

// date stuff
#define DAYLEN  (60 * 60 * 2)
#define HOURLEN (DAYLEN / 24)
#define MINLEN  (HOURLEN / 60)

static void trans_date(int t, int *phour, int *pmin)
{
	if (pmin) {
		*pmin = (t / MINLEN) % 60;
	}
	if (phour) {
		*phour = (t / HOURLEN) % 24;
	}
}

void display_screen(void)
{
	int h, m;
	int h1, h2, m1, m2;
	static int rh1 = 0, rh2 = 0, rm1 = 0, rm2 = 0;

	render_sprite(opt_sprite(999), dotx(DOT_TOP), doty(DOT_TOP), RENDERFX_NORMAL_LIGHT, RENDER_ALIGN_NORMAL);

	trans_date((int)realtime, &h, &m);

	h1 = h / 10 * 3;
	h2 = h % 10 * 3;
	m1 = m / 10 * 3;
	m2 = m % 10 * 3;

	if (h1 != rh1) {
		rh1++;
	}
	if (rh1 == 30) {
		rh1 = 0;
	}

	if (h2 != rh2) {
		rh2++;
	}
	if (rh2 == 30) {
		rh2 = 0;
	}

	if (m1 != rm1) {
		rm1++;
	}
	if (rm1 == 18) {
		rm1 = 0;
	}

	if (m2 != rm2) {
		rm2++;
	}
	if (rm2 == 30) {
		rm2 = 0;
	}

	render_sprite((unsigned int)(200 + rh1), dotx(DOT_TOP) + 730 + 0 * 10 - 2, doty(DOT_TOP) + 5 + 3,
	    RENDERFX_NORMAL_LIGHT, RENDER_ALIGN_NORMAL);
	render_sprite((unsigned int)(200 + rh2), dotx(DOT_TOP) + 730 + 1 * 10 - 2, doty(DOT_TOP) + 5 + 3,
	    RENDERFX_NORMAL_LIGHT, RENDER_ALIGN_NORMAL);
	render_sprite((unsigned int)(200 + rm1), dotx(DOT_TOP) + 734 + 2 * 10 - 2, doty(DOT_TOP) + 5 + 3,
	    RENDERFX_NORMAL_LIGHT, RENDER_ALIGN_NORMAL);
	render_sprite((unsigned int)(200 + rm2), dotx(DOT_TOP) + 734 + 3 * 10 - 2, doty(DOT_TOP) + 5 + 3,
	    RENDERFX_NORMAL_LIGHT, RENDER_ALIGN_NORMAL);

	sprintf(hover_time_text, "%02d:%02d Astonia Standard Time", h, m);

	if (game_options & GO_SMALLBOT) {
		render_sprite(opt_sprite(991), dotx(DOT_BOT), doty(DOT_BOT), RENDERFX_NORMAL_LIGHT, RENDER_ALIGN_NORMAL);
	} else {
		render_sprite(opt_sprite(998), dotx(DOT_BOT), doty(DOT_BOT), RENDERFX_NORMAL_LIGHT, RENDER_ALIGN_NORMAL);
	}
}

void display_text(void)
{
	int link;

	render_display_text();

	if ((link = render_scantext(mousex, mousey, hitsel))) {
		hittype = link;
	} else {
		hitsel[0] = 0;
	}

	display_cmd();
}

void display_mode(void)
{
	static char *speedtext[3] = {"NORMAL", "FAST", "STEALTH"};
	int sel;
	unsigned short int col;

	// walk
	if (butsel >= BUT_MOD_WALK0 && butsel <= BUT_MOD_WALK2) {
		sel = butsel - BUT_MOD_WALK0;
		col = sel == pspeed ? lightbluecolor : bluecolor;
	} else {
		sel = pspeed;
		col = lightbluecolor;
	}

	dx_copysprite_emerald(but[BUT_MOD_WALK0].x, but[BUT_MOD_WALK0].y, 4, sel == 0 ? 2 : pspeed == 0 ? 1 : 0);
	dx_copysprite_emerald(but[BUT_MOD_WALK1].x, but[BUT_MOD_WALK1].y, 4, sel == 1 ? 2 : pspeed == 1 ? 1 : 0);
	dx_copysprite_emerald(but[BUT_MOD_WALK2].x, but[BUT_MOD_WALK2].y, 4, sel == 2 ? 2 : pspeed == 2 ? 1 : 0);

	render_text(but[BUT_MOD_WALK0].x, but[BUT_MOD_WALK0].y + 7, bluecolor,
	    RENDER_TEXT_SMALL | RENDER_TEXT_FRAMED | RENDER_ALIGN_CENTER, "F6");
	render_text(but[BUT_MOD_WALK1].x, but[BUT_MOD_WALK1].y + 7, bluecolor,
	    RENDER_TEXT_SMALL | RENDER_TEXT_FRAMED | RENDER_ALIGN_CENTER, "F5");
	render_text(but[BUT_MOD_WALK2].x, but[BUT_MOD_WALK2].y + 7, bluecolor,
	    RENDER_TEXT_SMALL | RENDER_TEXT_FRAMED | RENDER_ALIGN_CENTER, "F7");

	if (*speedtext[sel]) {
		render_text(but[BUT_MOD_WALK0].x, but[BUT_MOD_WALK0].y - 13, col,
		    RENDER_TEXT_SMALL | RENDER_ALIGN_CENTER | RENDER_TEXT_FRAMED, speedtext[sel]);
	}
}

void display_selfspells(void)
{
	int cn = (int)map[mapmn(MAPDX / 2, MAPDY / 2)].cn;
	if (!cn) {
		return;
	}

	sprintf(hover_bless_text, "Bless: Not active");
	sprintf(hover_freeze_text, "Freeze: Not active");
	sprintf(hover_heal_text, "Heal: Not active");
	sprintf(hover_potion_text, "Potion: Not active");

	for (int n = 0; n < 4; n++) {
		int nr = find_cn_ceffect(cn, n);
		if (nr == -1) {
			continue;
		}

		switch (ceffect[nr].generic.type) {
		case 9: {
			int step = 50 - 50 * (int)(ceffect[nr].bless.stop - tick) /
			                    (int)(ceffect[nr].bless.stop - ceffect[nr].bless.start);
			render_push_clip();
			render_more_clip(0, 0, XRES, doty(DOT_SSP) + 119 - 68);
			if (ceffect[nr].bless.stop - tick < 24 * 30 && (tick & 4)) {
				render_sprite(997, dotx(DOT_SSP) + 2 * 10, doty(DOT_SSP) + step, RENDERFX_BRIGHT, RENDER_ALIGN_NORMAL);
			} else {
				render_sprite(
				    997, dotx(DOT_SSP) + 2 * 10, doty(DOT_SSP) + step, RENDERFX_NORMAL_LIGHT, RENDER_ALIGN_NORMAL);
			}
			render_pop_clip();
			sprintf(hover_bless_text, "Bless: %us to go", (ceffect[nr].bless.stop - tick) / 24);
			break;
		}
		case 10:
#define HEALDURATION (TICKS * 8)
			if (sv_ver == 35) {
				int step = 50 * (tick - ceffect[nr].heal.start) / HEALDURATION;
				render_push_clip();
				render_more_clip(0, 0, XRES, doty(DOT_SSP) + 119 - 68);
				render_sprite(
				    997, dotx(DOT_SSP) + 1 * 10, doty(DOT_SSP) + step, RENDERFX_NORMAL_LIGHT, RENDER_ALIGN_NORMAL);
				render_pop_clip();
				sprintf(hover_heal_text, "Heal: %.1fs to go", (ceffect[nr].heal.start + HEALDURATION - tick) / 24.0);
			}
			break;

		case 11:
			if (sv_ver == 30) {
				int step = 50 - 50 * (int)(ceffect[nr].freeze.stop - tick) /
				                    (int)(ceffect[nr].freeze.stop - ceffect[nr].freeze.start);
				render_push_clip();
				render_more_clip(0, 0, XRES, doty(DOT_SSP) + 119 - 68);
				render_sprite(
				    997, dotx(DOT_SSP) + 1 * 10, doty(DOT_SSP) + step, RENDERFX_NORMAL_LIGHT, RENDER_ALIGN_NORMAL);
				render_pop_clip();
				sprintf(hover_freeze_text, "Freeze: %us to go", (ceffect[nr].freeze.stop - tick) / 24);
			}
			break;
		case 14: {
			int step = 50 - 50 * (int)(ceffect[nr].potion.stop - tick) /
			                    (int)(ceffect[nr].potion.stop - ceffect[nr].potion.start);
			render_push_clip();
			render_more_clip(0, 0, XRES, doty(DOT_SSP) + 119 - 68);
			if (step >= 40 && (tick & 4)) {
				render_sprite(997, dotx(DOT_SSP) + 0 * 10, doty(DOT_SSP) + step, RENDERFX_BRIGHT, RENDER_ALIGN_NORMAL);
			} else {
				render_sprite(
				    997, dotx(DOT_SSP) + 0 * 10, doty(DOT_SSP) + step, RENDERFX_NORMAL_LIGHT, RENDER_ALIGN_NORMAL);
			}
			render_pop_clip();
			sprintf(hover_potion_text, "Potion: %us to go", (ceffect[nr].potion.stop - tick) / 24);
			break;
		}
		}
	}
}

void display_exp(void)
{
	static int last_exp = 0, exp_ticker = 0;

	sprintf(hover_level_text, "Level: unknown");

	int cn = (int)map[MAPDX * MAPDY / 2].cn;
	int level = player[cn].level;

	int expe = (int)experience;
	int clevel = exp2level(expe);
	int nlevel = level + 1;

	int step = level2exp(nlevel) - expe;
	int total = level2exp(nlevel) - level2exp(clevel);
	if (step > total) {
		step = total; // ugh. fix for level 1 with 0 exp
	}

	if (total) {
		if (last_exp != expe) {
			exp_ticker = 3;
			last_exp = expe;
		}

		render_push_clip();
		render_more_clip(0, 0, dotx(DOT_TOP) + 31 + 100 - (int)(100ll * step / total), doty(DOT_TOP) + 8 + 7);
		render_sprite(996, dotx(DOT_TOP) + 31, doty(DOT_TOP) + 7, exp_ticker ? RENDERFX_BRIGHT : RENDERFX_NORMAL_LIGHT,
		    RENDER_ALIGN_NORMAL);
		render_pop_clip();

		if (exp_ticker) {
			exp_ticker--;
		}

		sprintf(hover_level_text, "Level: From %d to %d", clevel, nlevel);
	}
}

char *_game_rankname[] = {
    "nobody", // 0
    "Private", // 1
    "Private First Class", // 2
    "Lance Corporal", // 3
    "Corporal", // 4
    "Sergeant", // 5     lvl 30
    "Staff Sergeant", // 6
    "Master Sergeant", // 7
    "First Sergeant", // 8     lvl 45
    "Sergeant Major", // 9
    "Second Lieutenant", // 10    lvl 55
    "First Lieutenant", // 11
    "Captain", // 12
    "Major", // 13
    "Lieutenant Colonel", // 14
    "Colonel", // 15
    "Brigadier General", // 16
    "Major General", // 17
    "Lieutenant General", // 18
    "General", // 19
    "Field Marshal", // 20    lvl 105
    "Knight of Astonia", // 21
    "Baron of Astonia", // 22
    "Earl of Astonia", // 23
    "Warlord of Astonia" // 24    lvl 125
};
char **game_rankname = _game_rankname;

int _game_rankcount = ARRAYSIZE(_game_rankname);
int *game_rankcount = &_game_rankcount;

DLL_EXPORT int mil_rank(int exp);

DLL_EXPORT int mil_rank(int exp)
{
	int n;

	for (n = 1; n < 50; n++) {
		if (exp < n * n * n) {
			return n - 1;
		}
	}
	return 99;
}

void display_military(void)
{
	int step, total, rank, cost1, cost2;

	sprintf(hover_rank_text, "Rank: none or unknown");

	rank = mil_rank((int)mil_exp);
	cost1 = rank * rank * rank;
	cost2 = (rank + 1) * (rank + 1) * (rank + 1);

	total = cost2 - cost1;
	step = (int)mil_exp - cost1;
	if (step > total) {
		step = total;
	}

	if (mil_exp && total) {
		if (rank < *game_rankcount - 1) {
			render_push_clip();
			render_more_clip(0, 0, dotx(DOT_TOP) + 31 + 100 * step / total, doty(DOT_TOP) + 8 + 24);
			render_sprite(993, dotx(DOT_TOP) + 31, doty(DOT_TOP) + 24, RENDERFX_NORMAL_LIGHT, RENDER_ALIGN_NORMAL);
			render_pop_clip();

			sprintf(hover_rank_text, "Rank: '%s' to '%s'", game_rankname[rank], game_rankname[rank + 1]);
		} else {
			sprintf(hover_rank_text, "%s", game_rankname[*game_rankcount - 1]);
		}
	}
}

void display_rage(void)
{
	int step;

	sprintf(hover_rage_text, "Rage: Not active");

	if (!value[0][sv_val(V_RAGE)] || !rage) {
		return;
	}

	if (sv_ver == 35) {
		step = 50 - 50 * rage / (value[0][V35_RAGE] + (int)(value[0][V35_TACTICS] * 0.15 + 0.1));
	} else {
		step = (int)(50 - 50 * rage / value[0][V3_RAGE]);
	}
	render_push_clip();
	render_more_clip(0, 0, 800, doty(DOT_SSP) + 119 - 68);
	render_sprite(997, dotx(DOT_SSP) + 3 * 10, doty(DOT_SSP) + step, RENDERFX_NORMAL_LIGHT, RENDER_ALIGN_NORMAL);
	render_pop_clip();

	if (sv_ver == 35) {
		sprintf(hover_rage_text, "Rage: +%d", rage / 4);
	} else {
		sprintf(hover_rage_text, "Rage: %d%%", 100 * rage / value[0][V3_RAGE]);
	}
}

void display_game_special(void)
{
	int dx;

	if (!display_gfx) {
		return;
	}

	switch (display_gfx) {
	// TODO: these are the ugly tutorial arrows
	// since we want to re-write the input parts of the
	// GUI there's no point in updating them now
	// so: Make a new tutorial. Eventually.
	case 1:
		render_sprite(50473, 343, 540, 14, 0);
		break;
	case 2:
		render_sprite(50473, 423, 167, 14, 0);
		break;
	case 3:
		dx = (tick - display_time) * 450 / 120;
		if (dx < 450) {
			render_sprite(50475, 175 + dx, 60, 14, 0);
		}
		break;
	case 4:
		render_sprite(50475, 218, 60, 14, 0);
		break;
	case 5:
		render_sprite(50475, 257, 60, 14, 0);
		break;
	case 6:
		render_sprite(50475, 23, 45, 14, 0);
		break;
	case 7:
		render_sprite(50475, 75, 47, 14, 0);
		break;
	case 8:
		render_sprite(50475, 763, 62, 14, 0);
		break;

	case 9:
		dx = (tick - display_time) * 150 / 120;
		if (dx < 150) {
			render_sprite(50474, 188, 447 + dx, 14, 0);
		}
		break;

	case 10:
		render_sprite(50474, 205, 459, 14, 0);
		break;

	case 11:
		dx = (tick - display_time) * 150 / 120;
		if (dx < 150) {
			render_sprite(50476, 200, 440 + dx, 14, 0);
		}
		break;

	case 12:
		dx = (tick - display_time) * 150 / 120;
		if (dx < 150) {
			render_sprite(50476, 618, 445 + dx, 14, 0);
		}
		break;

	case 13:
		render_sprite(50476, 625, 456, 14, 0);
		break;
	case 14:
		render_sprite(50476, 700, 456, 14, 0);
		break;
	case 15:
		render_sprite(50476, 741, 456, 14, 0);
		break;

	case 16:
		render_sprite(50476, 353, 203, 14, 0);
		break;

	case 17:
		render_sprite(50473, 722, 382, 14, 0);
		render_sprite(50475, 257, 60, 14, 0);
		break;

	// TODO: this is used to display the maps in earth underground
	// needs testing.
	default:
		render_sprite(display_gfx, 550, 210, 14, 0);
		break;
	}
}

int action_enabled = 1;

char v3_action_row[2][MAXACTIONSLOT] = {
    //  0   1   2   3   4   5   6   7   8   9   0   1   2   3
    {'a', 's', 'd', ' ', ' ', ' ', 'f', 'g', ' ', ' ', ' ', 'h', ' ', 'l'},
    {' ', 'q', 'w', 'e', 'r', 't', 'z', 'u', 'i', 'o', 'p', ' ', 'm', ' '}};

static char *v3_action_text[MAXACTIONSLOT] = {"Attack", "Fireball", "Lightning Ball", "Flash", "Freeze", "Magic Shield",
    "Bless", "Heal", "Warcry", "Pulse", "Firering", "Take/Use/Give/Drop", "Map", "Look"};

static char *v3_action_desc[MAXACTIONSLOT] = {"Attacks another character using your equipped weapon, or your hands.",
    "Throws a fireball. Explodes for huge splash damage when it hits.",
    "Throws a slow moving ball of lightning. It will deal medium damage over time to enemies it passes.",
    "Summons a small ball of lightning to your side. It will deal medium damage over time to enemies near you.",
    "Slows down enemies close to you.",
    "Summons a magic shield that will protect you from damage. Collapses when used up.",
    "Increases the basic attributes (WIS/INT/AGI/STR) of the target.", "Restores some of the target's hitpoints.",
    "Gives you a temporary Life Shield, blocking some damage. Slows enemies and might interrupt spellcasting in a "
    "fairly wide radius around you.",
    "Deals some damage to adjacent enemies. If an enemy is killed you will receive a small amount of their life force "
    "as mana.",
    "Deals high damage to adjacent enemies.",
    "Interact with items. Can be used to take or use an item on the ground, or to drop or give an item on your mouse "
    "cursor.",
    "Cycles between the minimap, the big map and no map.", "Look at characters or items in the world."};

static int v3_action_skill[MAXACTIONSLOT] = {V3_PERCEPT, V3_FIREBALL, V3_FLASH, V3_FLASH, V3_FREEZE, V3_MAGICSHIELD,
    V3_BLESS, V3_HEAL, V3_WARCRY, V3_PULSE, V3_FIREBALL, V3_PERCEPT, -1, -1};

// Astonia 4: W, A, S and D walk (wasd.c), so Attack and the balls moved to F, C, V and X
char v35_action_row[2][MAXACTIONSLOT] = {{'f', 'c', 'v', ' ', ' ', ' ', ' ', 'b', ' ', ' ', ' ', 'g', ' ', 'l'},
    {' ', 'q', 'x', 'e', 'r', 't', 'z', 'u', 'i', 'o', 'p', ' ', 'm', ' '}};

static char *v35_action_text[MAXACTIONSLOT] = {"Attack", "Fireball", "Lightning Ball", "Flash", "Freeze",
    "Magic Shield", "Bless", "Heal", "Warcry", "NOOP", "Firering", "Take/Use/Give/Drop", "Map", "Look"};

static char *v35_action_desc[MAXACTIONSLOT] = {"Attacks another character using your equipped weapon, or your hands.",
    "Throws a fireball. Explodes for huge splash damage when it hits.",
    "Throws a slow moving ball of lightning. It will deal medium damage over time to enemies it passes.",
    "Summons a small ball of lightning to your side. It will deal medium damage over time to enemies near you.",
    "Slows down enemies close to you.",
    "Summons a magic shield that will protect you from damage. Collapses when used up.",
    "Increases the basic attributes (WIS/INT/AGI/STR) of yourself.", "Restores some of the target's hitpoints.",
    "Gives you a temporary Life Shield, blocking some damage. Slows enemies and might interrupt spellcasting in a "
    "fairly wide radius around you.",
    "NOOP", "Deals high damage to adjacent enemies.",
    "Interact with items. Can be used to take or use an item on the ground, or to drop or give an item on your mouse "
    "cursor.",
    "Cycles between the minimap, the big map and no map.", "Look at characters or items in the world."};

static int v35_action_skill[MAXACTIONSLOT] = {V35_PERCEPT, V35_FIRE, V35_FLASH, V35_FLASH, V35_FREEZE, V35_MAGICSHIELD,
    V35_BLESS, V35_HEAL, V35_WARCRY, -2, V35_FIRE, V35_PERCEPT, -1, -1};

char (*action_row)[MAXACTIONSLOT] = v3_action_row;
static char **action_text = v3_action_text;
static char **action_desc = v3_action_desc;
static int *action_skill = v3_action_skill;

void set_v35_actions(void)
{
	action_row = v35_action_row;
	action_text = v35_action_text;
	action_desc = v35_action_desc;
	action_skill = v35_action_skill;
}

void actions_loaded(void)
{
	int i;

	for (i = 0; i < MAXACTIONSLOT; i++) {
		if (action_row[0][i] < 'a' || action_row[0][i] > 'z') {
			action_row[0][i] = '-';
		}
		if (action_row[1][i] < 'a' || action_row[1][i] > 'z') {
			action_row[1][i] = '-';
		}
	}

	if (sv_ver == 35) {
		wasd_fix_bindings(action_row[0], action_row[1], MAXACTIONSLOT); // saved keys on W/A/S/D
	}

	action_row[0][ACTION_FLASH] = ' ';
	action_row[0][ACTION_FREEZE] = ' ';
	action_row[0][ACTION_SHIELD] = ' ';
	if (sv_ver == 35) {
		action_row[0][ACTION_BLESS] = ' ';
	}
	action_row[0][ACTION_WARCRY] = ' ';
	action_row[0][ACTION_PULSE] = ' ';
	action_row[0][ACTION_FIRERING] = ' ';
	action_row[0][ACTION_MAP] = ' ';

	action_row[1][ACTION_ATTACK] = ' ';
	action_row[1][ACTION_TAKEGIVE] = ' ';
	action_row[1][ACTION_LOOK] = ' ';
}

int16_t has_action_skill(int i)
{
	if (action_skill[i] == -1) {
		return 1;
	}
	if (action_skill[i] == -2) {
		return 0;
	}
	return value[0][action_skill[i]];
}

// ----- Astonia 4 action bar (actionbar.h): placeholder look until the graphics phase -----

static int bar[BAR_SLOTS];
static int bar_ready = 0;
static int bar_picker = -1; // real slot whose picker is open
static int bar_picker_btn = 0;
static int bar_book = 0; // spell book open
static int bar_drag = BAR_EMPTY; // code dragged from the spell book

#define PICK_W   170
#define PICK_H   18
#define BOOK_COL 3
#define BOOK_W   150
#define BOOK_H   24

static int pick_codes[32], pick_n = 0, pick_x0 = 0, pick_y0 = 0;
static int book_x0 = 0, book_y0 = 0;

void actionbar_reset(void)
{
	bar_defaults(bar);
	bar_ready = 1;
}

static void bar_init(void)
{
	if (!bar_ready) {
		actionbar_reset();
	}
}

void actionbar_save(unsigned char *buf)
{
	bar_init();
	bar_save(bar, buf);
}

void actionbar_load(const unsigned char *buf, size_t len)
{
	bar_init();
	bar_load(bar, buf, len);
}

int actionbar_code(int slot)
{
	bar_init();
	if (slot < 0 || slot >= BAR_SLOTS) {
		return BAR_EMPTY;
	}
	return bar[slot];
}

// Does this client version have the action at all (v3.5 has no pulse)?
static int bar_exists(int code)
{
	int id = code % 100;

	return code >= 0 && id < MAXACTIONSLOT && action_skill[id] != -2 && action_row[code >= 100][id] != ' ';
}

// Does this character have the action, in this aim (character vs self/tile)?
int actionbar_usable(int code)
{
	int id, row;

	if (code < 0) {
		return 0;
	}
	id = code % 100;
	row = code >= 100;
	if (id >= MAXACTIONSLOT || !has_action_skill(id)) {
		return 0;
	}
	return action_row[row][id] != ' ';
}

static const char *bar_name(int code, int slot)
{
	static char buf[80];
	int id;

	if (code == BAR_EMPTY) {
		return "(empty)";
	}
	if (code == BAR_DEFAULT) {
		return slot == bar_mouse_slot(BAR_MOUSE_RIGHT) ? "Normal (look)" : "Normal (walk, attack, use)";
	}
	id = code % 100;
	if (code >= 100 && (id == ACTION_FIREBALL || id == ACTION_LBALL)) {
		snprintf(buf, sizeof(buf), "%s (at ground)", action_text[id]);
	} else if (code >= 100 && (id == ACTION_BLESS || id == ACTION_HEAL)) {
		snprintf(buf, sizeof(buf), "%s (self)", action_text[id]);
	} else {
		snprintf(buf, sizeof(buf), "%s", action_text[id]);
	}
	return buf;
}

// Bar buttons: 0-3 the keys, 4 a gap, 5-7 the mouse buttons. Returns the shown
// position (0..BAR_SHOWN-1) of button btn, or -1.
int actionbar_button_shown(int btn)
{
	if (btn >= 0 && btn < BAR_KEYS) {
		return btn;
	}
	if (btn > BAR_KEYS && btn <= BAR_KEYS + BAR_MOUSE) {
		return btn - 1;
	}
	return -1;
}

static int shown_button(int shown)
{
	return shown < BAR_KEYS ? shown : shown + 1;
}

static int bar_held_layer(void)
{
	return bar_layer(vk_shift, vk_alt);
}

void actionbar_open_picker(int btn)
{
	int shown = actionbar_button_shown(btn);

	if (shown < 0) {
		return;
	}
	bar_picker = bar_shown_slot(shown, bar_held_layer());
	bar_picker_btn = btn;
}

void actionbar_toggle_book(void)
{
	bar_book ^= 1;
	bar_picker = -1;
}

void actionbar_close(void)
{
	bar_book = 0;
	bar_picker = -1;
	bar_drag = BAR_EMPTY;
}

static void bar_set(int slot, int code)
{
	if (bar_assign(bar, slot, code)) {
		save_options();
	}
}

static int in_rect(int x, int y, int w, int h)
{
	return mousex >= x && mousex < x + w && mousey >= y && mousey < y + h;
}

// Actions the spell book lists: those this client version has.
static int book_codes[32], book_n = 0;

static void book_fill(void)
{
	int i;

	book_n = 0;
	for (i = 0; i < bar_nabilities && book_n < 32; i++) {
		if (bar_exists(bar_abilities[i])) {
			book_codes[book_n++] = bar_abilities[i];
		}
	}
}

static int book_hit(void)
{
	int i;

	for (i = 0; i < book_n; i++) {
		if (in_rect(book_x0 + (i % BOOK_COL) * BOOK_W, book_y0 + 20 + (i / BOOK_COL) * BOOK_H, BOOK_W, BOOK_H)) {
			return i;
		}
	}
	return -1;
}

static int book_inside(void)
{
	return bar_book && in_rect(book_x0 - 8, book_y0 - 8, BOOK_COL * BOOK_W + 16,
	                       20 + ((book_n + BOOK_COL - 1) / BOOK_COL) * BOOK_H + 16);
}

static int picker_hit(void)
{
	int i;

	for (i = 0; i < pick_n; i++) {
		if (in_rect(pick_x0, pick_y0 + i * PICK_H, PICK_W, PICK_H)) {
			return i;
		}
	}
	return -1;
}

// Mouse buttons for the picker, the spell book and dragging. Returns 1 if the
// event was used up here.
int actionbar_mouse(int what)
{
	int i, shown;

	if (!context_key_enabled()) {
		return 0;
	}

	switch (what) {
	case SDL_MOUM_LDOWN:
		if (bar_picker != -1) {
			return 1;
		}
		if (bar_book && (i = book_hit()) != -1 && actionbar_usable(book_codes[i])) {
			bar_drag = book_codes[i];
			return 1;
		}
		return book_inside();

	case SDL_MOUM_LUP:
		if (bar_drag != BAR_EMPTY) {
			if (actsel != -1 && (shown = actionbar_button_shown(actsel)) != -1) {
				bar_set(bar_shown_slot(shown, bar_held_layer()), bar_drag);
			}
			bar_drag = BAR_EMPTY;
			return 1;
		}
		if (bar_picker != -1) {
			if ((i = picker_hit()) != -1) {
				bar_set(bar_picker, pick_codes[i]);
			}
			bar_picker = -1;
			return 1;
		}
		return book_inside();

	case SDL_MOUM_RDOWN:
	case SDL_MOUM_RUP:
		if (bar_picker != -1 || bar_drag != BAR_EMPTY) {
			bar_picker = -1;
			bar_drag = BAR_EMPTY;
			return 1;
		}
		return book_inside();
	}
	return 0;
}

static void bar_icon(int code, int x, int y, unsigned char scale, int bright)
{
	RenderFX fx;

	bzero(&fx, sizeof(fx));
	fx.scale = scale;
	fx.sat = 14;
	fx.sprite = (unsigned int)(800 + code % 100);
	fx.ml = fx.ll = fx.rl = fx.ul = fx.dl = bright ? RENDERFX_BRIGHT : RENDERFX_NORMAL_LIGHT;
	render_sprite_fx(&fx, x, y);
}

static const char *bar_label(int shown, int layer)
{
	static const char *keys = "QERF";
	static const char *mouse[BAR_MOUSE] = {"LMB", "RMB", "MMB"};
	static const char *pre[BAR_LAYERS] = {"", "S+", "A+", "SA+"};
	static char buf[16];

	if (shown >= BAR_KEYS) {
		return mouse[shown - BAR_KEYS];
	}
	snprintf(buf, sizeof(buf), "%s%c", pre[layer], keys[shown]);
	return buf;
}

static void display_picker(void)
{
	int i, code, slot = bar_picker, mouse = slot >= BAR_KEYS * BAR_LAYERS, h;

	pick_n = 0;
	for (i = 0; i < bar_nabilities && pick_n < 30; i++) {
		if (actionbar_usable(bar_abilities[i])) {
			pick_codes[pick_n++] = bar_abilities[i];
		}
	}
	pick_codes[pick_n++] = mouse ? BAR_DEFAULT : BAR_EMPTY;

	h = pick_n * PICK_H;
	pick_x0 = butx(BUT_ACT_BEG + bar_picker_btn) - PICK_W / 2;
	pick_y0 = buty(BUT_ACT_BEG + bar_picker_btn) - 30 - h;
	render_shaded_rect(pick_x0 - 4, pick_y0 - 18, pick_x0 + PICK_W + 4, pick_y0 + h + 4, 0, 170);
	render_text(pick_x0, pick_y0 - 15, IRGB(31, 31, 20), RENDER_TEXT_LEFT, "Put on this slot:");

	i = picker_hit();
	for (int n = 0; n < pick_n; n++) {
		code = pick_codes[n];
		if (n == i) {
			render_shaded_rect(
			    pick_x0, pick_y0 + n * PICK_H, pick_x0 + PICK_W, pick_y0 + (n + 1) * PICK_H, IRGB(8, 8, 16), 200);
		}
		if (code >= 0) {
			bar_icon(code, pick_x0 + 9, pick_y0 + n * PICK_H + 9, 40, n == i);
		}
		render_text(pick_x0 + 22, pick_y0 + n * PICK_H + 4, code == bar[slot] ? IRGB(31, 31, 10) : IRGB(31, 31, 31),
		    RENDER_TEXT_LEFT, bar_name(code, slot));
	}
}

static void display_book(void)
{
	int i, code, hit, rows, usable;

	book_fill();
	rows = (book_n + BOOK_COL - 1) / BOOK_COL;
	book_x0 = (XRES - BOOK_COL * BOOK_W) / 2;
	book_y0 = doty(DOT_MTL) + 60;
	render_shaded_rect(
	    book_x0 - 8, book_y0 - 8, book_x0 + BOOK_COL * BOOK_W + 8, book_y0 + 20 + rows * BOOK_H + 8, 0, 180);
	render_text(book_x0, book_y0, IRGB(31, 31, 20), RENDER_TEXT_LEFT,
	    "Spell book (placeholder): drag a skill onto the bar. K or Escape closes.");

	hit = book_hit();
	for (i = 0; i < book_n; i++) {
		int x = book_x0 + (i % BOOK_COL) * BOOK_W, y = book_y0 + 20 + (i / BOOK_COL) * BOOK_H;

		code = book_codes[i];
		usable = actionbar_usable(code);
		if (i == hit && usable) {
			render_shaded_rect(x, y, x + BOOK_W - 4, y + BOOK_H - 2, IRGB(8, 8, 16), 200);
		}
		bar_icon(code, x + 11, y + 11, 50, i == hit && usable);
		render_text(x + 26, y + 7, usable ? IRGB(31, 31, 31) : IRGB(14, 14, 14), RENDER_TEXT_LEFT, bar_name(code, -1));
	}
	if (hit != -1) {
		int y = book_y0 + 20 + rows * BOOK_H + 14;

		render_shaded_rect(book_x0 - 8, y - 4, book_x0 + BOOK_COL * BOOK_W + 8, y + 40, 0, 180);
		render_text_break(
		    book_x0, y, book_x0 + BOOK_COL * BOOK_W, IRGB(31, 31, 31), 0, action_desc[book_codes[hit] % 100]);
	}
}

void display_action(void)
{
	int shown, slot, code, layer, btn;
	static const char *layer_name[BAR_LAYERS] = {"", "Shift", "Alt", "Shift+Alt"};

	if (!context_key_enabled()) {
		return;
	}
	bar_init();

	if (bar_book) {
		display_book();
	}

	if (context_action_enabled()) {
		layer = bar_held_layer();
		for (shown = 0; shown < BAR_SHOWN; shown++) {
			btn = shown_button(shown);
			slot = bar_shown_slot(shown, layer);
			code = bar[slot];

			render_shaded_rect(butx(BUT_ACT_BEG + btn) - 17, buty(BUT_ACT_BEG + btn) - 17, butx(BUT_ACT_BEG + btn) + 17,
			    buty(BUT_ACT_BEG + btn) + 17, 0, actsel == btn ? 200 : 120);
			if (actionbar_usable(code)) {
				bar_icon(code, butx(BUT_ACT_BEG + btn), buty(BUT_ACT_BEG + btn), 80, actsel == btn);
			} else if (code == BAR_DEFAULT) {
				render_text(
				    butx(BUT_ACT_BEG + btn), buty(BUT_ACT_BEG + btn) - 4, IRGB(20, 20, 20), RENDER_ALIGN_CENTER, "std");
			}
			render_text(butx(BUT_ACT_BEG + btn), buty(BUT_ACT_BEG + btn) + 9, IRGB(31, 31, 31),
			    RENDER_TEXT_FRAMED | RENDER_ALIGN_CENTER, bar_label(shown, layer));

			if (actsel == btn && bar_picker == -1 && bar_drag == BAR_EMPTY) {
				render_text(butx(BUT_ACT_BEG + btn), buty(BUT_ACT_BEG + btn) - 30, IRGB(31, 31, 31),
				    RENDER_TEXT_FRAMED | RENDER_ALIGN_CENTER,
				    code >= 0 && !actionbar_usable(code) ? "(not learned)" : bar_name(code, slot));
				render_text(butx(BUT_ACT_BEG + btn), buty(BUT_ACT_BEG + btn) - 42, IRGB(20, 20, 20),
				    RENDER_TEXT_FRAMED | RENDER_ALIGN_CENTER, "Click to change");
			}
		}
		if (layer) {
			render_text(butx(BUT_ACT_BEG) - 24, buty(BUT_ACT_BEG) - 4, IRGB(31, 31, 10),
			    RENDER_TEXT_FRAMED | RENDER_ALIGN_CENTER, layer_name[layer]);
		}
		if (bar_picker != -1) {
			display_picker();
		}
	}

	if (bar_drag != BAR_EMPTY) {
		bar_icon(bar_drag, mousex, mousey, 70, 1);
	}

	{
		RenderFX fx;

		bzero(&fx, sizeof(fx));
		fx.scale = 80;
		fx.sat = 14;
		fx.sprite = context_action_enabled() ? 853 : 852;
		fx.ml = fx.ll = fx.rl = fx.ul = fx.dl = butsel == BUT_ACT_OPN ? RENDERFX_BRIGHT : RENDERFX_NORMAL_LIGHT;
		render_sprite_fx(&fx, butx(BUT_ACT_OPN), buty(BUT_ACT_OPN));
		if (butsel == BUT_ACT_OPN) {
			render_text(butx(BUT_ACT_OPN), buty(BUT_ACT_OPN) - 30, IRGB(31, 31, 31),
			    RENDER_TEXT_FRAMED | RENDER_ALIGN_CENTER, "Hide/Show (K: spell book)");
		}
	}
}

void display_action_open(void)
{
	action_enabled ^= 1;
	save_options();
}

static void display_bar(int sx, int sy, int perc, unsigned short color, int xs, int ys)
{
	perc = perc * ys / 100;
	render_shaded_rect(sx - 1, sy - 1, sx + xs + 1, sy + ys + 1, 0, 120);
	if (perc < 100) {
		render_shaded_rect(sx, sy, sx + xs, sy + ys - perc, IRGB(0, 0, 0), 95);
	}
	if (perc > 0) {
		render_shaded_rect(sx, sy + ys - perc, sx + xs, sy + ys, color, 95);
	}
}

#define WARCRYCOST (12)

static int warcryperccost(void)
{
	if (sv_ver == 35) {
		return 100 * WARCRYCOST / value[0][sv_val(V_ENDURANCE)];
	}

	if (value[0][sv_val(V_ENDURANCE)]) {
		return 100 * value[0][sv_val(V_WARCRY)] / value[0][sv_val(V_ENDURANCE)] / 3 + 1;
	} else {
		return 911;
	}
}

void display_selfbars(void)
{
	int lifep, shieldp, endup, manap;
	if (plrmn == -1) {
		return;
	}
	int x, y;
	int xs = 7, ys = 67, xd = 3;

	if (!(game_options & GO_BIGBAR)) {
		return;
	}

	x = dotx(DOT_MTL) + 7;
	y = doty(DOT_MTL) + 7;

	lifep = map[plrmn].health;
	shieldp = map[plrmn].shield;
	manap = map[plrmn].mana;
	if (value[0][sv_val(V_ENDURANCE)]) {
		endup = (int)(100 * endurance / value[0][sv_val(V_ENDURANCE)]);
	} else {
		endup = 100;
	}

	lifep = min(110, lifep);
	shieldp = min(110, shieldp);
	manap = min(110, manap);
	endup = min(110, endup);

	display_bar(x, y, lifep, healthcolor, xs, ys);
	display_bar(x + xs + xd, y, shieldp, shieldcolor, xs, ys);
	if (!value[0][sv_val(V_MANA)]) {
		display_bar(x + xs * 2 + xd * 2, y, endup, endurancecolor, xs, ys);
		if (value[0][sv_val(V_WARCRY)]) {
			int wpc = warcryperccost();
			for (int i = wpc; i < 100; i += wpc) {
				int j;
				j = i * ys / 100;
				if (i < endup) {
					render_line(x + xs * 2 + xd * 2, y + ys - j, x + xs * 3 + xd * 2, y + ys - j, 0x0000);
				} else {
					render_line(x + xs * 2 + xd * 2, y + ys - j, x + xs * 3 + xd * 2, y + ys - j, 0xffff);
				}
			}
		}
	} else {
		display_bar(x + xs * 2 + xd * 2, y, manap, manacolor, xs, ys);
	}
}
