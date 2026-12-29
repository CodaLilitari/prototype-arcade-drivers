// license:BSD-3-Clause
// copyright-holders:Aaron Giles, Andrei Kiralv
/***************************************************************************

    Atari "Space Lords" (1985), for the Gauntlet board

    An unreleased game by Ed Logg in the style of Warlords, for up to four
    players. Atari stopped working on it in December 1985. It has nothing to
    do with the Space Lords of 1992. The ROMs are the ones that Dutchman2000
    released on March 31, 2026. He built them from Atari's own files.

    The board is the one of Gauntlet. Its emulation is a shortened copy of
    MAME's gauntlet.cpp by Aaron Giles. Only the controls are different. They
    were worked out from the program:

    803004   R  buttons, active low, two bits for each player:
                bit 0 shield and start, bit 1 power
    803006   R  position of one dial, 8 bits
    803124   W  0 keeps the dial counter cleared
    803126   W  the rising edge selects the next dial

    The program clears the counter, reads the dial of player 4, and then does
    a clock pulse before each of the players 1 to 3. The test program calls
    the dials "whirly-gigs".

    Not in the release, because the game uses the parts of Gauntlet:

    - the sound program with the coin switches (136037-120.16r and
      136037-119.16s)
    - the characters (136037-104.6p)

    Both are optional here. Without them, the game is silent, a small program
    counts the coins, and a plain font shows the text.

    The game was never finished:

    - The self test shows errors for the program ROMs and goes on.
    - After an error, and when the main loop takes longer than 64 frames, the
      program jumps to $10000. That must have been a tool of the developers.
      It isn't in the release. There is a restart in its place here. This
      happens once with empty settings, while the program sets them up.
    - With the coin option "Free Play", it divides by zero at the end of a
      game and gets there, too. The game starts without coins anyway.
    - In the test menu, the values change with button 1 (minus) and 2 (plus)
      of player 3, and the lines with those of player 4. It counts 20 to 25
      pulses for a step, as if a dial was connected there.

    Changes to the board, tools and text by Red (Claude Opus 5.6, by
    Anthropic).

***************************************************************************/

#include "emu.h"

#include "atarimo.h"

#include "cpu/m6502/m6502.h"
#include "cpu/m68000/m68010.h"
#include "machine/74259.h"
#include "machine/eeprompar.h"
#include "machine/gen_latch.h"
#include "machine/timer.h"
#include "machine/watchdog.h"
#include "sound/pokey.h"
#include "sound/tms5220.h"
#include "sound/ymopm.h"

#include "emupal.h"
#include "screen.h"
#include "speaker.h"
#include "tilemap.h"

#include <algorithm>
#include <iterator>
#include <vector>


namespace {

class spacelords_state : public driver_device
{
public:
	spacelords_state(const machine_config &mconfig, device_type type, const char *tag) :
		driver_device(mconfig, type, tag),
		m_maincpu(*this, "maincpu"),
		m_audiocpu(*this, "audiocpu"),
		m_soundlatch(*this, "soundlatch"),
		m_mainlatch(*this, "mainlatch"),
		m_ym2151(*this, "ymsnd"),
		m_pokey(*this, "pokey"),
		m_tms5220(*this, "tms"),
		m_soundctl(*this, "soundctl"),
		m_gfxdecode(*this, "gfxdecode"),
		m_screen(*this, "screen"),
		m_playfield_tilemap(*this, "playfield"),
		m_alpha_tilemap(*this, "alpha"),
		m_xscroll(*this, "xscroll"),
		m_yscroll(*this, "yscroll"),
		m_mob(*this, "mob"),
		m_803008(*this, "803008"),
		m_dial(*this, "DIAL%u", 1U)
	{ }

	void spacelords(machine_config &config) ATTR_COLD;
	void init_spacelords() ATTR_COLD;

protected:
	virtual void machine_start() override ATTR_COLD;
	virtual void video_start() override ATTR_COLD;

private:
	required_device<cpu_device> m_maincpu;
	required_device<cpu_device> m_audiocpu;
	required_device<generic_latch_8_device> m_soundlatch;
	required_device<generic_latch_8_device> m_mainlatch;
	required_device<ym2151_device> m_ym2151;
	required_device<pokey_device> m_pokey;
	required_device<tms5220_device> m_tms5220;
	required_device<ls259_device> m_soundctl;
	required_device<gfxdecode_device> m_gfxdecode;
	required_device<screen_device> m_screen;
	required_device<tilemap_device> m_playfield_tilemap;
	required_device<tilemap_device> m_alpha_tilemap;
	required_shared_ptr<uint16_t> m_xscroll;
	required_shared_ptr<uint16_t> m_yscroll;
	required_device<atari_motion_objects_device> m_mob;
	required_ioport m_803008;
	required_ioport_array<4> m_dial;

	uint8_t m_playfield_tile_bank = 0;
	uint8_t m_dial_count = 0;
	uint8_t m_dial_run = 0;
	uint8_t m_dial_clock = 0;

	static const atari_motion_objects_config s_mob_config;

	void make_font(uint8_t *font) ATTR_COLD;

	uint16_t dial_r();
	void dial_run_w(int state);
	void dial_clock_w(int state);

	void video_int_ack_w(uint16_t data);
	TIMER_DEVICE_CALLBACK_MEMBER(scanline_update);
	uint8_t sound_irq_ack_r();
	void sound_irq_ack_w(uint8_t data);
	void sound_reset_w(int state);
	uint8_t switch_6502_r();
	void speech_squeak_w(int state);
	template <uint8_t Which> void coin_counter_w(int state);
	void mixer_w(uint8_t data);

	TILE_GET_INFO_MEMBER(get_alpha_tile_info);
	TILE_GET_INFO_MEMBER(get_playfield_tile_info);
	uint32_t screen_update(screen_device &screen, bitmap_ind16 &bitmap, const rectangle &cliprect);
	void xscroll_w(offs_t offset, uint16_t data, uint16_t mem_mask = ~0);
	void yscroll_w(offs_t offset, uint16_t data, uint16_t mem_mask = ~0);

	void main_map(address_map &map) ATTR_COLD;
	void sound_map(address_map &map) ATTR_COLD;
};


/*************************************
 *
 *  Controls
 *
 *************************************/

uint16_t spacelords_state::dial_r()
{
	return 0xff00 | m_dial[(m_dial_count - 1) & 3]->read();
}


void spacelords_state::dial_run_w(int state)
{
	m_dial_run = state;
}


void spacelords_state::dial_clock_w(int state)
{
	if (state && !m_dial_clock)
		m_dial_count = m_dial_run ? ((m_dial_count + 1) & 3) : 0;
	m_dial_clock = state;
}


/*************************************
 *
 *  Video
 *
 *************************************/

TILE_GET_INFO_MEMBER(spacelords_state::get_alpha_tile_info)
{
	uint16_t const data = m_alpha_tilemap->basemem_read(tile_index);
	int const code = data & 0x3ff;
	int const color = ((data >> 10) & 0x0f) | ((data >> 9) & 0x20);
	int const opaque = data & 0x8000;
	tileinfo.set(1, code, color, opaque ? TILE_FORCE_LAYER0 : 0);
}


TILE_GET_INFO_MEMBER(spacelords_state::get_playfield_tile_info)
{
	uint16_t const data = m_playfield_tilemap->basemem_read(tile_index);
	int const code = ((m_playfield_tile_bank * 0x1000) + (data & 0xfff)) ^ 0x800;
	int const color = 0x18 + ((data >> 12) & 7);
	tileinfo.set(0, code, color, (data >> 15) & 1);
}


const atari_motion_objects_config spacelords_state::s_mob_config =
{
	0,                  // index to which gfx system
	1,                  // number of motion object banks
	1,                  // are the entries linked?
	1,                  // are the entries split?
	0,                  // render in reverse order?
	0,                  // render in swapped X/Y order?
	0,                  // does the neighbor bit affect the next object?
	8,                  // pixels per SLIP entry (0 for no-slip)
	1,                  // pixel offset for SLIPs
	0,                  // maximum number of links to visit/scanline (0=all)

	0x100,              // base palette entry
	0,                  // transparent pen index

	{{ 0,0,0,0x03ff }}, // mask for the link
	{{ 0x7fff,0,0,0 }}, // mask for the code index
	{{ 0,0x000f,0,0 }}, // mask for the color
	{{ 0,0xff80,0,0 }}, // mask for the X position
	{{ 0,0,0xff80,0 }}, // mask for the Y position
	{{ 0,0,0x0038,0 }}, // mask for the width, in tiles
	{{ 0,0,0x0007,0 }}, // mask for the height, in tiles
	{{ 0,0,0x0040,0 }}, // mask for the horizontal flip
	{{ 0 }},            // mask for the vertical flip
	{{ 0 }},            // mask for the priority
	{{ 0 }},            // mask for the neighbor
	{{ 0 }},            // mask for absolute coordinates

	{{ 0 }},            // mask for the special value
	0                   // resulting value to indicate "special"
};


void spacelords_state::machine_start()
{
	save_item(NAME(m_dial_count));
	save_item(NAME(m_dial_run));
	save_item(NAME(m_dial_clock));
}


void spacelords_state::video_start()
{
	// modify the motion object code lookup table to account for the code XOR
	for (auto &elem : m_mob->code_lookup())
		elem ^= 0x800;

	save_item(NAME(m_playfield_tile_bank));
}


void spacelords_state::xscroll_w(offs_t offset, uint16_t data, uint16_t mem_mask)
{
	uint16_t const oldxscroll = *m_xscroll;
	COMBINE_DATA(m_xscroll);

	// if something changed, force a partial update
	if (*m_xscroll != oldxscroll)
	{
		m_screen->update_partial(m_screen->vpos());

		m_playfield_tilemap->set_scrollx(0, *m_xscroll);
		m_mob->set_xscroll(*m_xscroll & 0x1ff);
	}
}


void spacelords_state::yscroll_w(offs_t offset, uint16_t data, uint16_t mem_mask)
{
	uint16_t const oldyscroll = *m_yscroll;
	COMBINE_DATA(m_yscroll);

	// if something changed, force a partial update
	if (*m_yscroll != oldyscroll)
	{
		m_screen->update_partial(m_screen->vpos());

		// if the bank changed, mark all tiles dirty
		if (m_playfield_tile_bank != (*m_yscroll & 3))
		{
			m_playfield_tile_bank = *m_yscroll & 3;
			m_playfield_tilemap->mark_all_dirty();
		}

		m_playfield_tilemap->set_scrolly(0, *m_yscroll >> 7);
		m_mob->set_yscroll((*m_yscroll >> 7) & 0x1ff);
	}
}


uint32_t spacelords_state::screen_update(screen_device &screen, bitmap_ind16 &bitmap, const rectangle &cliprect)
{
	m_mob->draw_async(cliprect);
	m_playfield_tilemap->draw(screen, bitmap, cliprect, 0, 0);

	// draw and merge the motion objects
	bitmap_ind16 &mobitmap = m_mob->bitmap();
	m_mob->iterate_dirty_rects(
			cliprect,
			[&bitmap, &mobitmap] (rectangle const &rect)
			{
				for (int y = rect.top(); y <= rect.bottom(); y++)
				{
					uint16_t const *const mo = &mobitmap.pix(y);
					uint16_t *const pf = &bitmap.pix(y);
					for (int x = rect.left(); x <= rect.right(); x++)
					{
						if (mo[x] != 0xffff)
						{
							// pen 1 clears bit 0x80 of the playfield color
							if ((mo[x] & 0x0f) == 1)
								pf[x] ^= 0x80;
							else
								pf[x] = mo[x];
						}
					}
				}
			});

	m_alpha_tilemap->draw(screen, bitmap, cliprect, 0, 0);
	return 0;
}


/*************************************
 *
 *  Interrupts and sound
 *
 *************************************/

void spacelords_state::video_int_ack_w(uint16_t data)
{
	m_maincpu->set_input_line(M68K_IRQ_4, CLEAR_LINE);
}


TIMER_DEVICE_CALLBACK_MEMBER(spacelords_state::scanline_update)
{
	// sound IRQ is on 32V
	if (param & 32)
		m_audiocpu->set_input_line(m6502_device::IRQ_LINE, ASSERT_LINE);
}


uint8_t spacelords_state::sound_irq_ack_r()
{
	if (!machine().side_effects_disabled())
		m_audiocpu->set_input_line(m6502_device::IRQ_LINE, CLEAR_LINE);
	return 0xff;
}


void spacelords_state::sound_irq_ack_w(uint8_t data)
{
	m_audiocpu->set_input_line(m6502_device::IRQ_LINE, CLEAR_LINE);
}


void spacelords_state::sound_reset_w(int state)
{
	m_audiocpu->set_input_line(INPUT_LINE_RESET, state ? CLEAR_LINE : ASSERT_LINE);
	m_soundctl->clear_w(state);
	if (!state)
	{
		m_mainlatch->acknowledge_w();
		mixer_w(0);
	}
}


uint8_t spacelords_state::switch_6502_r()
{
	int temp = 0x30;

	if (m_soundlatch->pending_r()) temp ^= 0x80;
	if (m_mainlatch->pending_r()) temp ^= 0x40;
	if (!m_tms5220->readyq_r()) temp ^= 0x20;
	if (BIT(~m_803008->read(), 3)) temp ^= 0x10;

	return temp;
}


void spacelords_state::speech_squeak_w(int state)
{
	uint8_t const data = 5 | (state ? 2 : 0);
	m_tms5220->set_unscaled_clock(14.318181_MHz_XTAL / 2 / (16 - data));
}


template <uint8_t Which>
void spacelords_state::coin_counter_w(int state)
{
	machine().bookkeeping().coin_counter_w(Which, state);
}


void spacelords_state::mixer_w(uint8_t data)
{
	m_ym2151->set_output_gain(ALL_OUTPUTS, (data & 7) / 7.0f);
	m_pokey->set_output_gain(ALL_OUTPUTS, ((data >> 3) & 3) / 3.0f);
	m_tms5220->set_output_gain(ALL_OUTPUTS, ((data >> 5) & 7) / 7.0f);
}


/*************************************
 *
 *  Memory maps
 *
 *************************************/

void spacelords_state::main_map(address_map &map)
{
	map.unmap_value_high();
	map(0x000000, 0x037fff).mirror(0x280000).rom();
	map(0x040000, 0x07ffff).mirror(0x280000).rom();

	// MBUS
	map(0x800000, 0x801fff).mirror(0x2fc000).ram();
	map(0x802000, 0x8023ff).mirror(0x2fcc00).rw("eeprom", FUNC(eeprom_parallel_28xx_device::read), FUNC(eeprom_parallel_28xx_device::write)).umask16(0x00ff);
	map(0x803004, 0x803005).mirror(0x2fcef0).portr("803004");
	map(0x803006, 0x803007).mirror(0x2fcef0).r(FUNC(spacelords_state::dial_r));
	map(0x803008, 0x803009).mirror(0x2fcef0).portr("803008");
	map(0x80300f, 0x80300f).mirror(0x2fcef0).r(m_mainlatch, FUNC(generic_latch_8_device::read));
	map(0x803100, 0x803101).mirror(0x2fce8e).w("watchdog", FUNC(watchdog_timer_device::reset16_w));
	map(0x803120, 0x80312f).mirror(0x2fce80).w("outlatch", FUNC(ls259_device::write_d0)).umask16(0x00ff);
	map(0x803140, 0x803141).mirror(0x2fce8e).w(FUNC(spacelords_state::video_int_ack_w));
	map(0x803150, 0x803151).mirror(0x2fce8e).w("eeprom", FUNC(eeprom_parallel_28xx_device::unlock_write16));
	map(0x803171, 0x803171).mirror(0x2fce8e).w(m_soundlatch, FUNC(generic_latch_8_device::write));

	// VBUS
	map(0x900000, 0x901fff).mirror(0x2c8000).ram().w(m_playfield_tilemap, FUNC(tilemap_device::write16)).share("playfield");
	map(0x902000, 0x903fff).mirror(0x2c8000).ram().share("mob");
	map(0x904000, 0x904fff).mirror(0x2c8000).ram();
	map(0x905000, 0x905f7f).mirror(0x2c8000).ram().w(m_alpha_tilemap, FUNC(tilemap_device::write16)).share("alpha");
	map(0x905f6e, 0x905f6f).mirror(0x2c8000).ram().w(FUNC(spacelords_state::yscroll_w)).share(m_yscroll);
	map(0x905f80, 0x905fff).mirror(0x2c8000).ram().share("mob:slip");
	map(0x910000, 0x9107ff).mirror(0x2cf800).ram().w("palette", FUNC(palette_device::write16)).share("palette");
	map(0x930000, 0x930001).mirror(0x2cfffe).w(FUNC(spacelords_state::xscroll_w)).share(m_xscroll);
}


void spacelords_state::sound_map(address_map &map)
{
	map.unmap_value_high();
	map(0x0000, 0x0fff).mirror(0x2000).ram();
	map(0x1000, 0x100f).mirror(0x27c0).w(m_mainlatch, FUNC(generic_latch_8_device::write));
	map(0x1010, 0x101f).mirror(0x27c0).r(m_soundlatch, FUNC(generic_latch_8_device::read));
	map(0x1020, 0x102f).mirror(0x27c0).portr("COIN").w(FUNC(spacelords_state::mixer_w));
	map(0x1030, 0x1030).mirror(0x27cf).r(FUNC(spacelords_state::switch_6502_r));
	map(0x1030, 0x1037).mirror(0x27c8).w(m_soundctl, FUNC(ls259_device::write_d7));
	map(0x1800, 0x180f).mirror(0x27c0).rw(m_pokey, FUNC(pokey_device::read), FUNC(pokey_device::write));
	map(0x1810, 0x1811).mirror(0x27ce).rw(m_ym2151, FUNC(ym2151_device::read), FUNC(ym2151_device::write));
	map(0x1820, 0x182f).mirror(0x27c0).w(m_tms5220, FUNC(tms5220_device::data_w));
	map(0x1830, 0x183f).mirror(0x27c0).rw(FUNC(spacelords_state::sound_irq_ack_r), FUNC(spacelords_state::sound_irq_ack_w));
	map(0x4000, 0xffff).rom();
}


/*************************************
 *
 *  Port definitions
 *
 *************************************/

static INPUT_PORTS_START( spacelords )
	PORT_START("803004")
	PORT_BIT( 0x0001, IP_ACTIVE_LOW, IPT_BUTTON2 ) PORT_PLAYER(1) PORT_NAME("P1 Shield / Start")
	PORT_BIT( 0x0002, IP_ACTIVE_LOW, IPT_BUTTON1 ) PORT_PLAYER(1) PORT_NAME("P1 Power")
	PORT_BIT( 0x0004, IP_ACTIVE_LOW, IPT_BUTTON2 ) PORT_PLAYER(2) PORT_NAME("P2 Shield / Start")
	PORT_BIT( 0x0008, IP_ACTIVE_LOW, IPT_BUTTON1 ) PORT_PLAYER(2) PORT_NAME("P2 Power")
	PORT_BIT( 0x0010, IP_ACTIVE_LOW, IPT_BUTTON2 ) PORT_PLAYER(3) PORT_NAME("P3 Shield / Start")
	PORT_BIT( 0x0020, IP_ACTIVE_LOW, IPT_BUTTON1 ) PORT_PLAYER(3) PORT_NAME("P3 Power")
	PORT_BIT( 0x0040, IP_ACTIVE_LOW, IPT_BUTTON2 ) PORT_PLAYER(4) PORT_NAME("P4 Shield / Start")
	PORT_BIT( 0x0080, IP_ACTIVE_LOW, IPT_BUTTON1 ) PORT_PLAYER(4) PORT_NAME("P4 Power")
	PORT_BIT( 0xff00, IP_ACTIVE_LOW, IPT_UNUSED )

	PORT_START("803008")
	PORT_BIT( 0x0007, IP_ACTIVE_HIGH, IPT_UNUSED )
	PORT_SERVICE( 0x0008, IP_ACTIVE_LOW )
	PORT_BIT( 0x0010, IP_ACTIVE_HIGH, IPT_CUSTOM ) PORT_READ_LINE_DEVICE_MEMBER("mainlatch", FUNC(generic_latch_8_device::pending_r))
	PORT_BIT( 0x0020, IP_ACTIVE_HIGH, IPT_CUSTOM ) PORT_READ_LINE_DEVICE_MEMBER("soundlatch", FUNC(generic_latch_8_device::pending_r))
	PORT_BIT( 0x0040, IP_ACTIVE_LOW,  IPT_CUSTOM ) PORT_READ_LINE_DEVICE_MEMBER("screen", FUNC(screen_device::vblank))
	PORT_BIT( 0xff80, IP_ACTIVE_HIGH, IPT_UNUSED )

	PORT_START("COIN")  // 1020 (sound)
	PORT_BIT( 0x01, IP_ACTIVE_LOW, IPT_COIN4 )
	PORT_BIT( 0x02, IP_ACTIVE_LOW, IPT_COIN3 )
	PORT_BIT( 0x04, IP_ACTIVE_LOW, IPT_COIN2 )
	PORT_BIT( 0x08, IP_ACTIVE_LOW, IPT_COIN1 )
	PORT_BIT( 0xf0, IP_ACTIVE_LOW, IPT_UNUSED )

	PORT_START("DIAL1")
	PORT_BIT( 0xff, 0x00, IPT_DIAL ) PORT_SENSITIVITY(30) PORT_KEYDELTA(6) PORT_PLAYER(1)

	PORT_START("DIAL2")
	PORT_BIT( 0xff, 0x00, IPT_DIAL ) PORT_SENSITIVITY(30) PORT_KEYDELTA(6) PORT_PLAYER(2)

	PORT_START("DIAL3")
	PORT_BIT( 0xff, 0x00, IPT_DIAL ) PORT_SENSITIVITY(30) PORT_KEYDELTA(6) PORT_PLAYER(3)

	PORT_START("DIAL4")
	PORT_BIT( 0xff, 0x00, IPT_DIAL ) PORT_SENSITIVITY(30) PORT_KEYDELTA(6) PORT_PLAYER(4)
INPUT_PORTS_END


/*************************************
 *
 *  Machine driver
 *
 *************************************/

static const gfx_layout anlayout =
{
	8,8,
	RGN_FRAC(1,1),
	2,
	{ 0, 4 },
	{ 0, 1, 2, 3, 8, 9, 10, 11 },
	{ 0*16, 1*16, 2*16, 3*16, 4*16, 5*16, 6*16, 7*16 },
	8*16
};


static GFXDECODE_START( gfx_spacelords )
	GFXDECODE_ENTRY( "spr_tiles", 0, gfx_8x8x4_planar,  256, 32 )
	GFXDECODE_ENTRY( "chars",     0, anlayout,            0, 64 )
GFXDECODE_END


void spacelords_state::spacelords(machine_config &config)
{
	// basic machine hardware
	M68010(config, m_maincpu, 14.318181_MHz_XTAL / 2);
	m_maincpu->set_addrmap(AS_PROGRAM, &spacelords_state::main_map);

	M6502(config, m_audiocpu, 14.318181_MHz_XTAL / 8);
	m_audiocpu->set_addrmap(AS_PROGRAM, &spacelords_state::sound_map);

	EEPROM_2804(config, "eeprom").lock_after_write(true);

	ls259_device &outlatch(LS259(config, "outlatch"));
	outlatch.q_out_cb<2>().set(FUNC(spacelords_state::dial_run_w));
	outlatch.q_out_cb<3>().set(FUNC(spacelords_state::dial_clock_w));
	outlatch.q_out_cb<7>().set(FUNC(spacelords_state::sound_reset_w));

	TIMER(config, "scantimer").configure_scanline(FUNC(spacelords_state::scanline_update), m_screen, 0, 32);

	WATCHDOG_TIMER(config, "watchdog").set_vblank_count(m_screen, 8);

	// video hardware
	GFXDECODE(config, m_gfxdecode, "palette", gfx_spacelords);

	PALETTE(config, "palette").set_format(palette_device::IRGB_4444, 1024);

	TILEMAP(config, m_playfield_tilemap, m_gfxdecode, 2, 8, 8, TILEMAP_SCAN_COLS, 64, 64).set_info_callback(FUNC(spacelords_state::get_playfield_tile_info));
	TILEMAP(config, m_alpha_tilemap, m_gfxdecode, 2, 8, 8, TILEMAP_SCAN_ROWS, 64, 31, 0).set_info_callback(FUNC(spacelords_state::get_alpha_tile_info));

	ATARI_MOTION_OBJECTS(config, m_mob, m_screen, spacelords_state::s_mob_config);
	m_mob->set_gfxdecode(m_gfxdecode);

	SCREEN(config, m_screen, SCREEN_TYPE_RASTER);
	m_screen->set_video_attributes(VIDEO_UPDATE_BEFORE_VBLANK);
	m_screen->set_raw(14.318181_MHz_XTAL / 2, 456, 0, 336, 262, 0, 240);
	m_screen->set_screen_update(FUNC(spacelords_state::screen_update));
	m_screen->set_palette("palette");
	m_screen->screen_vblank().set_inputline(m_maincpu, M68K_IRQ_4, ASSERT_LINE);

	// sound hardware
	SPEAKER(config, "speaker", 2).front();

	GENERIC_LATCH_8(config, m_soundlatch);
	m_soundlatch->data_pending_callback().set_inputline(m_audiocpu, m6502_device::NMI_LINE);
	m_soundlatch->data_pending_callback().append([this] (int state) { if (state) machine().scheduler().perfect_quantum(attotime::from_usec(100)); });

	GENERIC_LATCH_8(config, m_mainlatch);
	m_mainlatch->data_pending_callback().set_inputline(m_maincpu, M68K_IRQ_6);

	YM2151(config, m_ym2151, 14.318181_MHz_XTAL / 4);
	m_ym2151->add_route(1, "speaker", 0.48, 0);
	m_ym2151->add_route(0, "speaker", 0.48, 1);

	POKEY(config, m_pokey, 14.318181_MHz_XTAL / 8);
	m_pokey->add_route(ALL_OUTPUTS, "speaker", 0.32, 0);
	m_pokey->add_route(ALL_OUTPUTS, "speaker", 0.32, 1);

	TMS5220C(config, m_tms5220, 14.318181_MHz_XTAL / 2 / 11);
	m_tms5220->add_route(ALL_OUTPUTS, "speaker", 0.80, 0);
	m_tms5220->add_route(ALL_OUTPUTS, "speaker", 0.80, 1);

	LS259(config, m_soundctl);
	m_soundctl->q_out_cb<0>().set(m_ym2151, FUNC(ym2151_device::reset_w)); // music reset, low reset
	m_soundctl->q_out_cb<1>().set(m_tms5220, FUNC(tms5220_device::wsq_w)); // speech write, active low
	m_soundctl->q_out_cb<2>().set(m_tms5220, FUNC(tms5220_device::rsq_w)); // speech reset, active low
	m_soundctl->q_out_cb<3>().set(FUNC(spacelords_state::speech_squeak_w)); // speech squeak, low = 650 Hz
	m_soundctl->q_out_cb<4>().set(FUNC(spacelords_state::coin_counter_w<1>)); // coins 3 & 4 combined
	m_soundctl->q_out_cb<5>().set(FUNC(spacelords_state::coin_counter_w<0>)); // coins 1 & 2 combined
}


/*************************************
 *
 *  Stand-ins for what isn't in the release
 *
 *************************************/

// Counts the coins like the sound program of Gauntlet, but makes no sound. The source is in tools/make_coin_program.py
static const uint8_t f_coin_program[] =
{
	0x78, 0xd8, 0xa2, 0xff, 0x9a, 0xa9, 0x00, 0xa2, 0x1f, 0x95, 0x00, 0xca, 0x10, 0xfb, 0xad, 0x10,
	0x10, 0xad, 0x20, 0x10, 0x49, 0xff, 0x85, 0x01, 0xa2, 0x00, 0xa5, 0x01, 0x3d, 0x68, 0xc0, 0xd0,
	0x04, 0x95, 0x10, 0xf0, 0x24, 0xb5, 0x10, 0xc9, 0xff, 0xf0, 0x1e, 0xf6, 0x10, 0xb5, 0x10, 0xc9,
	0x08, 0xd0, 0x16, 0xa5, 0x00, 0x18, 0x7d, 0x6c, 0xc0, 0x3d, 0x70, 0xc0, 0x85, 0x02, 0xbd, 0x70,
	0xc0, 0x49, 0xff, 0x25, 0x00, 0x05, 0x02, 0x85, 0x00, 0xe8, 0xe0, 0x04, 0xd0, 0xcc, 0xa0, 0x00,
	0x88, 0xd0, 0xfd, 0x8d, 0x30, 0x18, 0x4c, 0x11, 0xc0, 0x48, 0xad, 0x10, 0x10, 0xc9, 0x03, 0xd0,
	0x05, 0xa5, 0x00, 0x8d, 0x00, 0x10, 0x68, 0x40, 0x08, 0x04, 0x02, 0x01, 0x01, 0x04, 0x10, 0x40,
	0x03, 0x0c, 0x30, 0xc0
};


// A plain font for the characters 20 to 5F
static const uint8_t f_font[64][8] =
{
	{ 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00 }, // space
	{ 0x18, 0x18, 0x18, 0x18, 0x18, 0x00, 0x18, 0x00 }, // !
	{ 0x66, 0x66, 0x44, 0x00, 0x00, 0x00, 0x00, 0x00 }, // "
	{ 0x24, 0x7e, 0x24, 0x24, 0x7e, 0x24, 0x00, 0x00 }, // #
	{ 0x18, 0x3e, 0x60, 0x3c, 0x06, 0x7c, 0x18, 0x00 }, // $
	{ 0x62, 0x64, 0x0c, 0x18, 0x30, 0x26, 0x46, 0x00 }, // %
	{ 0x38, 0x6c, 0x38, 0x6e, 0xdc, 0x6e, 0x3b, 0x00 }, // &
	{ 0x18, 0x18, 0x10, 0x00, 0x00, 0x00, 0x00, 0x00 }, // '
	{ 0x0c, 0x18, 0x30, 0x30, 0x30, 0x18, 0x0c, 0x00 }, // (
	{ 0x30, 0x18, 0x0c, 0x0c, 0x0c, 0x18, 0x30, 0x00 }, // )
	{ 0x00, 0x66, 0x3c, 0xff, 0x3c, 0x66, 0x00, 0x00 }, // *
	{ 0x00, 0x18, 0x18, 0x7e, 0x18, 0x18, 0x00, 0x00 }, // +
	{ 0x00, 0x00, 0x00, 0x00, 0x00, 0x18, 0x18, 0x30 }, // ,
	{ 0x00, 0x00, 0x00, 0x7e, 0x00, 0x00, 0x00, 0x00 }, // -
	{ 0x00, 0x00, 0x00, 0x00, 0x00, 0x18, 0x18, 0x00 }, // .
	{ 0x02, 0x06, 0x0c, 0x18, 0x30, 0x60, 0x40, 0x00 }, // /
	{ 0x3c, 0x66, 0x6e, 0x76, 0x66, 0x66, 0x3c, 0x00 }, // 0
	{ 0x18, 0x38, 0x18, 0x18, 0x18, 0x18, 0x3c, 0x00 }, // 1
	{ 0x3c, 0x66, 0x06, 0x0c, 0x18, 0x30, 0x7e, 0x00 }, // 2
	{ 0x3c, 0x66, 0x06, 0x1c, 0x06, 0x66, 0x3c, 0x00 }, // 3
	{ 0x0c, 0x1c, 0x2c, 0x4c, 0x7e, 0x0c, 0x0c, 0x00 }, // 4
	{ 0x7e, 0x60, 0x7c, 0x06, 0x06, 0x66, 0x3c, 0x00 }, // 5
	{ 0x3c, 0x66, 0x60, 0x7c, 0x66, 0x66, 0x3c, 0x00 }, // 6
	{ 0x7e, 0x06, 0x0c, 0x18, 0x18, 0x30, 0x30, 0x00 }, // 7
	{ 0x3c, 0x66, 0x66, 0x3c, 0x66, 0x66, 0x3c, 0x00 }, // 8
	{ 0x3c, 0x66, 0x66, 0x3e, 0x06, 0x66, 0x3c, 0x00 }, // 9
	{ 0x00, 0x60, 0x60, 0x00, 0x00, 0x60, 0x60, 0x00 }, // :
	{ 0x00, 0x18, 0x18, 0x00, 0x00, 0x18, 0x18, 0x30 }, // ;
	{ 0x0c, 0x18, 0x30, 0x60, 0x30, 0x18, 0x0c, 0x00 }, // <
	{ 0x00, 0x00, 0x7e, 0x00, 0x7e, 0x00, 0x00, 0x00 }, // =
	{ 0x60, 0x30, 0x18, 0x0c, 0x18, 0x30, 0x60, 0x00 }, // >
	{ 0x3c, 0x66, 0x06, 0x0c, 0x18, 0x00, 0x18, 0x00 }, // ?
	{ 0x3c, 0x66, 0x6e, 0x6e, 0x60, 0x62, 0x3c, 0x00 }, // @
	{ 0x3c, 0x66, 0x66, 0x7e, 0x66, 0x66, 0x66, 0x00 }, // A
	{ 0x7c, 0x66, 0x66, 0x7c, 0x66, 0x66, 0x7c, 0x00 }, // B
	{ 0x3c, 0x66, 0x60, 0x60, 0x60, 0x66, 0x3c, 0x00 }, // C
	{ 0x78, 0x6c, 0x66, 0x66, 0x66, 0x6c, 0x78, 0x00 }, // D
	{ 0x7e, 0x60, 0x60, 0x7c, 0x60, 0x60, 0x7e, 0x00 }, // E
	{ 0x7e, 0x60, 0x60, 0x7c, 0x60, 0x60, 0x60, 0x00 }, // F
	{ 0x3c, 0x66, 0x60, 0x6e, 0x66, 0x66, 0x3e, 0x00 }, // G
	{ 0x66, 0x66, 0x66, 0x7e, 0x66, 0x66, 0x66, 0x00 }, // H
	{ 0x3c, 0x18, 0x18, 0x18, 0x18, 0x18, 0x3c, 0x00 }, // I
	{ 0x06, 0x06, 0x06, 0x06, 0x06, 0x66, 0x3c, 0x00 }, // J
	{ 0x66, 0x6c, 0x78, 0x70, 0x78, 0x6c, 0x66, 0x00 }, // K
	{ 0x60, 0x60, 0x60, 0x60, 0x60, 0x60, 0x7e, 0x00 }, // L
	{ 0xc6, 0xee, 0xfe, 0xd6, 0xc6, 0xc6, 0xc6, 0x00 }, // M
	{ 0x66, 0x76, 0x7e, 0x7e, 0x6e, 0x66, 0x66, 0x00 }, // N
	{ 0x3c, 0x66, 0x66, 0x66, 0x66, 0x66, 0x3c, 0x00 }, // O
	{ 0x7c, 0x66, 0x66, 0x7c, 0x60, 0x60, 0x60, 0x00 }, // P
	{ 0x3c, 0x66, 0x66, 0x66, 0x6a, 0x6c, 0x36, 0x00 }, // Q
	{ 0x7c, 0x66, 0x66, 0x7c, 0x6c, 0x66, 0x66, 0x00 }, // R
	{ 0x3c, 0x66, 0x60, 0x3c, 0x06, 0x66, 0x3c, 0x00 }, // S
	{ 0x7e, 0x18, 0x18, 0x18, 0x18, 0x18, 0x3c, 0x00 }, // T
	{ 0x66, 0x66, 0x66, 0x66, 0x66, 0x66, 0x3c, 0x00 }, // U
	{ 0x66, 0x66, 0x66, 0x66, 0x66, 0x3c, 0x18, 0x00 }, // V
	{ 0xc6, 0xc6, 0xc6, 0xd6, 0xfe, 0xee, 0xc6, 0x00 }, // W
	{ 0x66, 0x66, 0x3c, 0x18, 0x3c, 0x66, 0x66, 0x00 }, // X
	{ 0x66, 0x66, 0x66, 0x3c, 0x18, 0x18, 0x18, 0x00 }, // Y
	{ 0x7e, 0x06, 0x0c, 0x18, 0x30, 0x60, 0x7e, 0x00 }, // Z
	{ 0x3c, 0x30, 0x30, 0x30, 0x30, 0x30, 0x3c, 0x00 }, // [
	{ 0x40, 0x60, 0x30, 0x18, 0x0c, 0x06, 0x02, 0x00 }, // backslash
	{ 0x3c, 0x0c, 0x0c, 0x0c, 0x0c, 0x0c, 0x3c, 0x00 }, // ]
	{ 0x18, 0x3c, 0x66, 0x42, 0x00, 0x00, 0x00, 0x00 }, // ^
	{ 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x7e }, // _
};


void spacelords_state::make_font(uint8_t *font)
{
	auto const put =
			[font] (int code, uint8_t const *rows, int pen)
			{
				for (int y = 0; y < 8; y++)
				{
					for (int half = 0; half < 2; half++)
					{
						uint8_t const dots = (rows[y] >> (half ? 0 : 4)) & 0x0f;
						font[code * 16 + y * 2 + half] = (BIT(pen, 1) ? (dots << 4) : 0) | (BIT(pen, 0) ? dots : 0);
					}
				}
			};

	memset(font, 0, 0x4000);

	// small characters, with small letters shown as capitals. Capitals come in two more colors
	for (int code = 0x20; code < 0x80; code++)
		put(code, f_font[code - ((code < 0x60) ? 0x20 : 0x40)], 3);
	for (int letter = 1; letter <= 26; letter++)
	{
		put(letter, f_font[0x20 + letter], 1);
		put(letter + 0x80, f_font[0x20 + letter], 2);
	}

	// the word SCORE in three characters
	static const uint8_t score[3][8] =
	{
		{ 0x00, 0x73, 0x84, 0x64, 0x14, 0xe3, 0x00, 0x00 },
		{ 0x00, 0x99, 0x25, 0x25, 0x25, 0x99, 0x00, 0x00 },
		{ 0x00, 0xcf, 0x28, 0xce, 0x88, 0x4f, 0x00, 0x00 }
	};
	for (int i = 0; i < 3; i++)
		put(0xa8 + i, score[i], 3);

	// Large characters are made of four small ones, and some letters share a corner. The program has the list:
	// a number for each character at $34D6, and four corners for each number at $3406
	uint16_t const *const rom = reinterpret_cast<uint16_t const *>(memregion("maincpu")->base());
	auto const byte = [rom] (offs_t address) { return uint8_t(rom[address >> 1] >> (BIT(address, 0) ? 0 : 8)); };
	std::vector<bool> done(0x100);
	for (int code = 0x21; code < 0x60; code++)
	{
		int const number = byte(0x34d6 + code);
		if (!number)
			continue;
		for (int corner = 0; corner < 4; corner++)
		{
			uint8_t const piece = byte(0x3406 + number * 4 + corner);
			if (done[piece] || (corner >= 2 && !piece))
				continue;
			done[piece] = true;
			uint8_t rows[8];
			for (int y = 0; y < 8; y++)
			{
				uint8_t const dots = f_font[code - 0x20][(corner & 1) * 4 + (y >> 1)] >> ((corner & 2) ? 0 : 4);
				rows[y] = 0;
				for (int x = 0; x < 4; x++)
					rows[y] |= BIT(dots, x) ? (3 << (x * 2)) : 0;
			}
			put(0x100 + piece, rows, 3);
		}
	}
}


void spacelords_state::init_spacelords()
{
	// a restart where the program expects a tool of the developers:
	// MOVEA.L ($0).W,A7   MOVEA.L ($4).W,A0   JMP (A0)
	static const uint16_t restart[] = { 0x2e78, 0x0000, 0x2078, 0x0004, 0x4ed0 };
	uint16_t *const rom = reinterpret_cast<uint16_t *>(memregion("maincpu")->base());
	std::copy(std::begin(restart), std::end(restart), &rom[0x10000 / 2]);

	uint8_t *const sound = memregion("audiocpu")->base();
	if (sound[0xfffd] == 0xff)
	{
		std::copy(std::begin(f_coin_program), std::end(f_coin_program), &sound[0xc000]);
		static const uint8_t vectors[] = { 0x59, 0xc0, 0x00, 0xc0, 0x67, 0xc0 };
		std::copy(std::begin(vectors), std::end(vectors), &sound[0xfffa]);
	}

	uint8_t *const font = memregion("chars")->base();
	if (std::all_of(&font[0], &font[0x4000], [] (uint8_t data) { return data == 0xff; }))
		make_font(font);
}


/*************************************
 *
 *  ROM definitions
 *
 *************************************/

ROM_START( spacelords )
	// Not dumped from chips. Built by Dutchman2000 from Atari's files. In the names of the program ROMs, "lo" is the even byte
	ROM_REGION16_BE( 0x80000, "maincpu", ROMREGION_ERASE00 )
	ROM_LOAD16_BYTE( "sl-os-0k-lo.bin",       0x008000, 0x004000, CRC(f8f1547c) SHA1(4caa780f957730b8cef383a7a1703d5bf0799b11) )
	ROM_CONTINUE(                             0x000000, 0x004000 )
	ROM_LOAD16_BYTE( "sl-os-0k-hi.bin",       0x008001, 0x004000, CRC(3d45dfee) SHA1(cefd9c48d174618a8ef4245e1681a131e2621524) )
	ROM_CONTINUE(                             0x000001, 0x004000 )
	ROM_LOAD16_BYTE( "sl-program-40k-lo.bin", 0x048000, 0x004000, CRC(43fd7e1b) SHA1(df7e34c04c6e16f4d907bbfd00fd1b962b2705cc) )
	ROM_CONTINUE(                             0x040000, 0x004000 )
	ROM_LOAD16_BYTE( "sl-program-40k-hi.bin", 0x048001, 0x004000, CRC(95fd9588) SHA1(c217e6443923508db86b4a28f68229bbc2cfa634) )
	ROM_CONTINUE(                             0x040001, 0x004000 )

	// from Gauntlet, optional
	ROM_REGION( 0x10000, "audiocpu", ROMREGION_ERASEFF )
	ROM_LOAD_OPTIONAL( "136037-120.16r",      0x004000, 0x004000, CRC(6ee7f3cc) SHA1(b86676340b06f07c164690862c1f6f75f30c080b) )
	ROM_LOAD_OPTIONAL( "136037-119.16s",      0x008000, 0x008000, CRC(fa19861f) SHA1(7568b4ab526bd5849f7ef70dfa6d1ef1f30c0abc) )

	// from Gauntlet, optional
	ROM_REGION( 0x04000, "chars", ROMREGION_ERASEFF )
	ROM_LOAD_OPTIONAL( "136037-104.6p",       0x000000, 0x004000, CRC(6c276a1d) SHA1(ec383a8fdcb28efb86b7f6ba4a3306fea5a09d72) )

	ROM_REGION( 0x40000, "spr_tiles", ROMREGION_INVERT | ROMREGION_ERASEFF )
	ROM_LOAD( "sl-mo-pl0-0k.bin",             0x000000, 0x004000, CRC(3fbc56f2) SHA1(a0996cf647f9636292dc46891691189e128bd230) )
	ROM_RELOAD(                               0x004000, 0x004000 )
	ROM_LOAD( "sl-mo-pl1-4k.bin",             0x010000, 0x004000, CRC(1f508ac7) SHA1(ef2575b463178472c382d182dc7241e5f1ffb4be) )
	ROM_RELOAD(                               0x014000, 0x004000 )
	ROM_LOAD( "sl-mo-pl2-8k.bin",             0x020000, 0x004000, CRC(6d830b7a) SHA1(5a9f0e13de05cb46a0ae202fffedd3882bd32772) )
	ROM_RELOAD(                               0x024000, 0x004000 )
	ROM_LOAD( "sl-mo-pl3-ck.bin",             0x030000, 0x004000, CRC(0eb9441b) SHA1(a02bd883eb77ed2ea84a2cc05cd76cfa41b6cf76) )
	ROM_RELOAD(                               0x034000, 0x004000 )
ROM_END

} // anonymous namespace


//    YEAR  NAME        PARENT  MACHINE     INPUT       STATE             INIT             ROT   COMPANY        FULLNAME                        FLAGS
GAME( 1985, spacelords, 0,      spacelords, spacelords, spacelords_state, init_spacelords, ROT0, "Atari Games", "Space Lords (1985 prototype)", MACHINE_SUPPORTS_SAVE )
