// license:BSD-3-Clause
// copyright-holders:Andrei Kiralv
/***************************************************************************

    Atari "Peter Pack Rat", first version (1984, DEC T-11)

    An early version of the game for its own board, a year before the one for
    Atari System 1. No schematics are available. Everything below comes from
    what the program does, except where noted. The ROM sets are the ones that
    Dutchman2000 released on November 17, 2026. He built them from Atari's own
    files. The playfield ROMs were rebuilt from the artwork.

    Written by Red (Claude Opus 5.6, by Anthropic).

    Main CPU (T-11, addresses in hex)
    0000-1FFF   RAM
    2000   R    bit 15   sound port is free
                bit 7    no byte from the sound CPU is waiting (active low)
                bit 6    self test switch (active low)
                bit 5-0  joystick and buttons (active low)
    2000   W    bit 7-5  ROM bank for E000-FFFF (3 to 7 are banks 0 to 4)
                bit 0    interrupt when the sound port is free
                Writing also acknowledges the vertical blank
    2800   RW   byte from and to the sound CPU
    2801   W    acknowledges the byte from the sound CPU
    3000-37FF   color RAM, 1024 x 12 bits: III RRR GGG BBB
    3800   W    horizontal scroll
    3A00   W    vertical scroll
    3C00-3FFF   2 x 16 x 16 x 4 bits: the winner when two sprites overlap
    4000-47FF   playfield map, 32 x 32 pictures of 16 x 16
    4800-487F   sprites, vertical position
    4880-48FF   sprites, picture (bit 14 and 11-9 bank, 13 flip, 12 double)
    4900-497F   sprites, horizontal position
    5000-5FFF   text, 64 columns
    8000-DFFF   ROM
    E000-FFFF   banked ROM

    Sound CPU (6502)
    0000-0FFF   RAM
    1000-17FF   RAM with battery
    1800-18FF   four POKEYs, each selected by one low address bit (4 to 7)
    2000   R    bit 7 byte to main is taken, bit 6 no byte from main, coins
    2800   R    byte from the main CPU
    3100   W    acknowledges the interrupt
    3200   W    acknowledges the byte from the main CPU
    3300   W    byte to the main CPU
    3400-3407   outputs, not identified

    Not known:
    - All clocks, the rate of the sound interrupt and the order of the POKEYs
    - What selects the second half of the table at 3C00. Only the first half
      is used here, so overlapping sprites may differ from the real board
    - The option switches. They are left open, which gives two coins per play
    - The inputs of the second player. The game can be played by two players
      in turns with the same controls

***************************************************************************/

#include "emu.h"

#include "cpu/m6502/m6502.h"
#include "cpu/t11/t11.h"
#include "machine/nvram.h"
#include "sound/pokey.h"

#include "emupal.h"
#include "screen.h"
#include "speaker.h"


namespace {

class packrat_t11_state : public driver_device
{
public:
	packrat_t11_state(const machine_config &mconfig, device_type type, const char *tag) :
		driver_device(mconfig, type, tag),
		m_maincpu(*this, "maincpu"),
		m_audiocpu(*this, "audiocpu"),
		m_pokey(*this, "pokey%u", 1U),
		m_palette(*this, "palette"),
		m_screen(*this, "screen"),
		m_bank(*this, "bank"),
		m_overlap(*this, "overlap"),
		m_playfield_map(*this, "playfield_map"),
		m_sprite_ram(*this, "sprite_ram"),
		m_text_ram(*this, "text_ram"),
		m_playfield_rom(*this, "playfield"),
		m_sprite_rom(*this, "sprites"),
		m_alpha_rom(*this, "alpha"),
		m_in(*this, "IN0"),
		m_coins(*this, "COINS")
	{ }

	void packrat_t11(machine_config &config) ATTR_COLD;

protected:
	virtual void machine_start() override ATTR_COLD;
	virtual void machine_reset() override ATTR_COLD;

private:
	required_device<t11_device> m_maincpu;
	required_device<m6502_device> m_audiocpu;
	required_device_array<pokey_device, 4> m_pokey;
	required_device<palette_device> m_palette;
	required_device<screen_device> m_screen;
	required_memory_bank m_bank;
	required_shared_ptr<uint16_t> m_overlap;
	required_shared_ptr<uint16_t> m_playfield_map;
	required_shared_ptr<uint16_t> m_sprite_ram;
	required_shared_ptr<uint16_t> m_text_ram;
	required_region_ptr<uint8_t> m_playfield_rom;
	required_region_ptr<uint16_t> m_sprite_rom;
	required_region_ptr<uint8_t> m_alpha_rom;
	required_ioport m_in;
	required_ioport m_coins;

	bitmap_ind16 m_sprites;
	uint16_t m_control = 0;
	uint16_t m_scroll[2] = { 0, 0 };
	uint8_t m_to_main = 0;
	uint8_t m_to_sound = 0;
	bool m_main_full = false;
	bool m_sound_full = false;
	bool m_vblank = false;

	static rgb_t IIIRRRGGGBBB(uint32_t raw);

	void update_interrupts();
	void vblank_w(int state);
	uint16_t control_r();
	void control_w(offs_t offset, uint16_t data, uint16_t mem_mask = ~0);
	template <unsigned Which> void scroll_w(offs_t offset, uint16_t data, uint16_t mem_mask = ~0);
	uint8_t main_port_r();
	void main_port_w(uint8_t data);
	void main_ack_w(uint8_t data);
	TIMER_CALLBACK_MEMBER(deliver_to_sound);

	INTERRUPT_GEN_MEMBER(sound_interrupt);
	uint8_t sound_status_r();
	uint8_t sound_port_r();
	void sound_port_w(uint8_t data);
	void sound_ack_w(uint8_t data);
	void sound_interrupt_ack_w(uint8_t data);
	uint8_t pokeys_r(offs_t offset);
	void pokeys_w(offs_t offset, uint8_t data);
	TIMER_CALLBACK_MEMBER(deliver_to_main);

	void draw_sprites(rectangle const &cliprect);
	uint32_t screen_update(screen_device &screen, bitmap_ind16 &bitmap, rectangle const &cliprect);

	void main_map(address_map &map) ATTR_COLD;
	void sound_map(address_map &map) ATTR_COLD;
};


void packrat_t11_state::machine_start()
{
	m_bank->configure_entries(0, 5, memregion("maincpu")->base() + 0xe000, 0x2000);
	m_sprites.allocate(512, 512);

	save_item(NAME(m_control));
	save_item(NAME(m_scroll));
	save_item(NAME(m_to_main));
	save_item(NAME(m_to_sound));
	save_item(NAME(m_main_full));
	save_item(NAME(m_sound_full));
	save_item(NAME(m_vblank));
}

void packrat_t11_state::machine_reset()
{
	m_control = 0x60;
	m_bank->set_entry(0);
	m_main_full = m_sound_full = m_vblank = false;
	update_interrupts();
}


/*************************************
 *  Main CPU
 *************************************/

void packrat_t11_state::update_interrupts()
{
	m_maincpu->set_input_line(t11_device::CP3_LINE, m_vblank ? ASSERT_LINE : CLEAR_LINE);
	m_maincpu->set_input_line(t11_device::CP2_LINE, (BIT(m_control, 0) && !m_sound_full) ? ASSERT_LINE : CLEAR_LINE);
	m_maincpu->set_input_line(t11_device::CP1_LINE, m_main_full ? ASSERT_LINE : CLEAR_LINE);
}

void packrat_t11_state::vblank_w(int state)
{
	if (state)
	{
		m_vblank = true;
		update_interrupts();
	}
}

uint16_t packrat_t11_state::control_r()
{
	return (m_in->read() & 0x7f7f) | (m_sound_full ? 0 : 0x8000) | (m_main_full ? 0 : 0x0080);
}

void packrat_t11_state::control_w(offs_t offset, uint16_t data, uint16_t mem_mask)
{
	COMBINE_DATA(&m_control);
	int const bank = BIT(m_control, 5, 3);
	m_bank->set_entry((bank >= 3) ? (bank - 3) : 0);
	m_vblank = false;
	update_interrupts();
}

template <unsigned Which>
void packrat_t11_state::scroll_w(offs_t offset, uint16_t data, uint16_t mem_mask)
{
	m_screen->update_partial(m_screen->vpos());
	COMBINE_DATA(&m_scroll[Which]);
}

uint8_t packrat_t11_state::main_port_r()
{
	return m_to_main;
}

void packrat_t11_state::main_port_w(uint8_t data)
{
	machine().scheduler().synchronize(timer_expired_delegate(FUNC(packrat_t11_state::deliver_to_sound), this), data);
	machine().scheduler().perfect_quantum(attotime::from_usec(100));
}

void packrat_t11_state::main_ack_w(uint8_t data)
{
	m_main_full = false;
	update_interrupts();
}

TIMER_CALLBACK_MEMBER(packrat_t11_state::deliver_to_sound)
{
	m_to_sound = param;
	m_sound_full = true;
	update_interrupts();
}

void packrat_t11_state::main_map(address_map &map)
{
	map(0x0000, 0x1fff).ram();
	map(0x2000, 0x2001).rw(FUNC(packrat_t11_state::control_r), FUNC(packrat_t11_state::control_w));
	map(0x2800, 0x2800).rw(FUNC(packrat_t11_state::main_port_r), FUNC(packrat_t11_state::main_port_w));
	map(0x2801, 0x2801).w(FUNC(packrat_t11_state::main_ack_w));
	map(0x3000, 0x37ff).ram().w(m_palette, FUNC(palette_device::write16)).share("palette");
	map(0x3800, 0x3801).w(FUNC(packrat_t11_state::scroll_w<0>));
	map(0x3a00, 0x3a01).w(FUNC(packrat_t11_state::scroll_w<1>));
	map(0x3c00, 0x3fff).ram().share(m_overlap);
	map(0x4000, 0x47ff).ram().share(m_playfield_map);
	map(0x4800, 0x4fff).ram().share(m_sprite_ram);
	map(0x5000, 0x5fff).ram().share(m_text_ram);
	map(0x8000, 0xdfff).rom().region("maincpu", 0x8000);
	map(0xe000, 0xffff).bankr(m_bank);
}


/*************************************
 *  Sound CPU
 *************************************/

INTERRUPT_GEN_MEMBER(packrat_t11_state::sound_interrupt)
{
	m_audiocpu->set_input_line(m6502_device::IRQ_LINE, ASSERT_LINE);
}

void packrat_t11_state::sound_interrupt_ack_w(uint8_t data)
{
	m_audiocpu->set_input_line(m6502_device::IRQ_LINE, CLEAR_LINE);
}

uint8_t packrat_t11_state::sound_status_r()
{
	return (m_coins->read() & 0x3f) | (m_main_full ? 0 : 0x80) | (m_sound_full ? 0 : 0x40);
}

uint8_t packrat_t11_state::sound_port_r()
{
	return m_to_sound;
}

void packrat_t11_state::sound_port_w(uint8_t data)
{
	machine().scheduler().synchronize(timer_expired_delegate(FUNC(packrat_t11_state::deliver_to_main), this), data);
}

void packrat_t11_state::sound_ack_w(uint8_t data)
{
	m_sound_full = false;
	update_interrupts();
}

TIMER_CALLBACK_MEMBER(packrat_t11_state::deliver_to_main)
{
	m_to_main = param;
	m_main_full = true;
	update_interrupts();
}

// The program uses 18E0, 18D0, 18B0 and 1870: a chip answers when its address bit is low
uint8_t packrat_t11_state::pokeys_r(offs_t offset)
{
	uint8_t data = 0xff;
	for (int i = 0; i < 4; i++)
		if (!BIT(offset, 4 + i))
			data &= m_pokey[i]->read(offset & 0x0f);
	return data;
}

void packrat_t11_state::pokeys_w(offs_t offset, uint8_t data)
{
	for (int i = 0; i < 4; i++)
		if (!BIT(offset, 4 + i))
			m_pokey[i]->write(offset & 0x0f, data);
}

void packrat_t11_state::sound_map(address_map &map)
{
	map(0x0000, 0x0fff).ram();
	map(0x1000, 0x17ff).ram().share("nvram");
	map(0x1800, 0x18ff).rw(FUNC(packrat_t11_state::pokeys_r), FUNC(packrat_t11_state::pokeys_w));
	map(0x2000, 0x2000).r(FUNC(packrat_t11_state::sound_status_r));
	map(0x2800, 0x2800).r(FUNC(packrat_t11_state::sound_port_r));
	map(0x3000, 0x3000).nopw();
	map(0x3100, 0x3100).w(FUNC(packrat_t11_state::sound_interrupt_ack_w));
	map(0x3200, 0x3200).w(FUNC(packrat_t11_state::sound_ack_w));
	map(0x3300, 0x3300).w(FUNC(packrat_t11_state::sound_port_w));
	map(0x3400, 0x35ff).nopw();
	map(0x4000, 0xffff).rom().region("audiocpu", 0x4000);
}


/*************************************
 *  Video
 *************************************/

// Checked against a picture by Dutchman2000: every color in it comes out the same
rgb_t packrat_t11_state::IIIRRRGGGBBB(uint32_t raw)
{
	int const i = (BIT(raw, 9, 3) + 1) * 255;
	return rgb_t(BIT(raw, 6, 3) * i / 56, BIT(raw, 3, 3) * i / 56, BIT(raw, 0, 3) * i / 56);
}

void packrat_t11_state::draw_sprites(rectangle const &cliprect)
{
	m_sprites.fill(0, cliprect);

	for (int entry = 63; entry >= 0; entry--)
	{
		uint16_t const picture = m_sprite_ram[0x40 + entry];
		int const bank = BIT(picture, 9, 3) | (BIT(picture, 14) << 3);
		if (!picture || (bank > 9))
			continue;

		int const height = BIT(picture, 12) ? 32 : 16;
		int const left = m_sprite_ram[0x80 + entry] & 0x1ff;
		int const top = 240 - (m_sprite_ram[entry] & 0x1ff) - height;

		for (int row = 0; row < height; row++)
		{
			int const y = (top + row) & 0x1ff;
			if ((y < cliprect.top()) || (y > cliprect.bottom()))
				continue;

			int const code = (picture + (row >> 4)) & 0x1ff;
			uint16_t const *const source = &m_sprite_rom[(bank << 14) | (code << 5) | ((row & 0x0f) << 1)];
			for (int column = 0; column < 8; column++)
			{
				int const x = (left + column) & 0x1ff;
				if (x > cliprect.right())
					continue;

				int const flipped = BIT(picture, 13) ? (7 - column) : column;
				uint16_t const word = source[flipped >> 2];
				int const shift = 3 - (flipped & 3);
				int const pen = (BIT(word, 4 + shift) << 3) | (BIT(word, shift) << 2) | (BIT(word, 12 + shift) << 1) | BIT(word, 8 + shift);
				if (pen)
				{
					uint16_t &target = m_sprites.pix(y, x);
					target = target ? (m_overlap[(pen << 4) | target] & 0x0f) : pen;
				}
			}
		}
	}
}

uint32_t packrat_t11_state::screen_update(screen_device &screen, bitmap_ind16 &bitmap, rectangle const &cliprect)
{
	draw_sprites(cliprect);

	for (int y = cliprect.top(); y <= cliprect.bottom(); y++)
	{
		int const map_y = (y + m_scroll[1]) & 0x1ff;
		for (int x = cliprect.left(); x <= cliprect.right(); x++)
		{
			// playfield: 16 x 16, two pixels per byte, the low half first
			int const map_x = (x + m_scroll[0]) & 0x1ff;
			uint16_t const tile = m_playfield_map[((map_y >> 4) << 5) | (map_x >> 4)];
			uint8_t const pair = m_playfield_rom[((tile & 0x0fff) << 7) | ((map_y & 0x0f) << 3) | ((map_x & 0x0f) >> 1)];
			int const playfield = BIT(map_x, 0) ? (pair >> 4) : (pair & 0x0f);

			// text: 8 x 8, starts in the third row
			uint8_t const character = m_text_ram[(((y >> 3) + 2) << 6) | (x >> 3)] & 0xff;
			uint8_t const quad = m_alpha_rom[(character << 4) | ((y & 7) << 1) | ((x & 7) >> 2)];
			int const text = character ? BIT(quad, 6 - 2 * (x & 3), 2) : 0;

			bitmap.pix(y, x) = (text << 8) | (m_sprites.pix(y, x) << 4) | playfield;
		}
	}
	return 0;
}


/*************************************
 *  Controls
 *************************************/

static INPUT_PORTS_START( packrat_t11 )
	PORT_START("IN0")
	PORT_BIT( 0x0001, IP_ACTIVE_LOW, IPT_JOYSTICK_RIGHT ) PORT_8WAY
	PORT_BIT( 0x0002, IP_ACTIVE_LOW, IPT_JOYSTICK_LEFT ) PORT_8WAY
	PORT_BIT( 0x0004, IP_ACTIVE_LOW, IPT_JOYSTICK_DOWN ) PORT_8WAY
	PORT_BIT( 0x0008, IP_ACTIVE_LOW, IPT_JOYSTICK_UP ) PORT_8WAY
	PORT_BIT( 0x0010, IP_ACTIVE_LOW, IPT_BUTTON1 ) PORT_NAME("Jump")
	PORT_BIT( 0x0020, IP_ACTIVE_LOW, IPT_BUTTON2 ) PORT_NAME("Throw")
	PORT_SERVICE( 0x0040, IP_ACTIVE_LOW )
	PORT_BIT( 0xff80, IP_ACTIVE_LOW, IPT_UNUSED )

	PORT_START("COINS")
	PORT_BIT( 0x01, IP_ACTIVE_LOW, IPT_COIN1 )
	PORT_BIT( 0x02, IP_ACTIVE_LOW, IPT_COIN2 )
	PORT_BIT( 0x04, IP_ACTIVE_LOW, IPT_COIN3 )
	PORT_BIT( 0x38, IP_ACTIVE_LOW, IPT_UNKNOWN )
INPUT_PORTS_END


/*************************************
 *  Machine
 *************************************/

void packrat_t11_state::packrat_t11(machine_config &config)
{
	T11(config, m_maincpu, XTAL(20'000'000) / 2); // guess, as on System 2
	m_maincpu->set_initial_mode(0x36ff);
	m_maincpu->set_addrmap(AS_PROGRAM, &packrat_t11_state::main_map);

	M6502(config, m_audiocpu, XTAL(14'318'181) / 8); // guess
	m_audiocpu->set_addrmap(AS_PROGRAM, &packrat_t11_state::sound_map);
	m_audiocpu->set_periodic_int(FUNC(packrat_t11_state::sound_interrupt), attotime::from_hz(240)); // guess

	config.set_maximum_quantum(attotime::from_hz(6000));

	NVRAM(config, "nvram", nvram_device::DEFAULT_ALL_0);

	SCREEN(config, m_screen, SCREEN_TYPE_RASTER);
	m_screen->set_raw(XTAL(14'318'181) / 2, 456, 0, 288, 262, 0, 240); // guess, as other Atari boards
	m_screen->set_screen_update(FUNC(packrat_t11_state::screen_update));
	m_screen->set_palette(m_palette);
	m_screen->screen_vblank().set(FUNC(packrat_t11_state::vblank_w));

	PALETTE(config, m_palette).set_format(2, &packrat_t11_state::IIIRRRGGGBBB, 1024);

	SPEAKER(config, "mono").front_center();
	for (auto &pokey : m_pokey)
		POKEY(config, pokey, XTAL(14'318'181) / 8).add_route(ALL_OUTPUTS, "mono", 0.30);
}


/*************************************
 *  ROMs
 *************************************/

ROM_START( peterpakt )
	ROM_REGION16_LE( 0x20000, "maincpu", 0 )
	ROM_LOAD16_BYTE( "pakrat_jun01_rom0_lo.bin", 0x08000, 0x04000, CRC(62dbcc8a) SHA1(c7ef27c438000cc54ab9bd3f9a1b254dc088f88c) )
	ROM_LOAD16_BYTE( "pakrat_jun01_rom0_hi.bin", 0x08001, 0x04000, CRC(1a8fe4f6) SHA1(17d62b5ae139607f42f8a2540e52ec0558398470) )
	ROM_LOAD16_BYTE( "pakrat_jun01_rom1_lo.bin", 0x10000, 0x04000, CRC(193190f2) SHA1(7dc08d41ac5315ddd5aaeee3f879541d25931c30) )
	ROM_LOAD16_BYTE( "pakrat_jun01_rom1_hi.bin", 0x10001, 0x04000, CRC(0e7942cc) SHA1(f5016830046fa8d8b5d0dccdf8f278ba2eba8799) )

	ROM_REGION( 0x10000, "audiocpu", 0 )
	ROM_LOAD( "pakaudio-4k.bin", 0x04000, 0x04000, CRC(61b5ecaa) SHA1(22eedb837a09d8adb54310cc1479d38ccac0d36d) )
	ROM_LOAD( "pakaudio-8k.bin", 0x08000, 0x04000, CRC(aeabb55a) SHA1(3e3558ac3b580b9dff0c21c525797a963cf32eaa) )
	ROM_LOAD( "pakaudio-ck.bin", 0x0c000, 0x04000, CRC(34a0442b) SHA1(8e4a7e899209a2030b94986bb247942f516716a0) )

	ROM_REGION( 0x1000, "alpha", 0 )
	ROM_LOAD( "pakrat_alpha_numeric.bin", 0x00000, 0x01000, CRC(4efea8f4) SHA1(5296d28c6a6238ebd50a0d226c927492aef2292d) )

	ROM_REGION16_LE( 0x80000, "sprites", ROMREGION_ERASE00 )
	ROM_LOAD16_BYTE( "pakrat_gfx_bank0_walk_lo.bin", 0x00000, 0x04000, CRC(357863e4) SHA1(3f82a98a8c12c2a306455a0926de500a54b06b3d) )
	ROM_LOAD16_BYTE( "pakrat_gfx_bank0_walk_hi.bin", 0x00001, 0x04000, CRC(5ddac992) SHA1(29a51eefd5025ae302ea7b58956fdcbc6364febc) )
	ROM_LOAD16_BYTE( "pakrat_gfx_bank1_actn0_lo.bin", 0x08000, 0x04000, CRC(4efe7e31) SHA1(ee5bf301df2b2cae08197d6636ceb5a0efe0ec78) )
	ROM_LOAD16_BYTE( "pakrat_gfx_bank1_actn0_hi.bin", 0x08001, 0x04000, CRC(91dbf695) SHA1(e88aa92c19a720536a7e10a4217fafa6ad51a952) )
	ROM_LOAD16_BYTE( "pakrat_gfx_bank2_actn1_lo.bin", 0x10000, 0x04000, CRC(f0265530) SHA1(807b6f026ccf28e142fc9d2d0dec4052474965d4) )
	ROM_LOAD16_BYTE( "pakrat_gfx_bank2_actn1_hi.bin", 0x10001, 0x04000, CRC(a7863c21) SHA1(cb04aaf7c70fa7f5e1cd015f7a16c544ec863358) )
	ROM_LOAD16_BYTE( "pakrat_gfx_bank3_pakall_lo.bin", 0x18000, 0x04000, CRC(8ad92683) SHA1(7c751122bf7d0c37d105dfbfb248484156fbda44) )
	ROM_LOAD16_BYTE( "pakrat_gfx_bank3_pakall_hi.bin", 0x18001, 0x04000, CRC(e97c800a) SHA1(b4f7c286a9a13841e60b5137650db72c6476fb09) )
	ROM_LOAD16_BYTE( "pakrat_gfx_bank4_tough_lo.bin", 0x20000, 0x04000, CRC(bd4d4421) SHA1(8b1d24b0a4654ac95bd8c7aa34570d3cfcdbef42) )
	ROM_LOAD16_BYTE( "pakrat_gfx_bank4_tough_hi.bin", 0x20001, 0x04000, CRC(7252b9a2) SHA1(f83d8bf1eb164954fc3d0c9b46302c196b96e6a2) )
	ROM_LOAD16_BYTE( "pakrat_gfx_bank5_buldog_lo.bin", 0x28000, 0x04000, CRC(660733fb) SHA1(2cbf521ec1c92a6c967681c081cd99c516ca74b9) )
	ROM_LOAD16_BYTE( "pakrat_gfx_bank5_buldog_hi.bin", 0x28001, 0x04000, CRC(16546ef0) SHA1(2bc9e8d18c0794bf19f92327da2e820056aa5f4d) )
	ROM_LOAD16_BYTE( "pakrat_gfx_bank6_pakspi_lo.bin", 0x30000, 0x04000, CRC(1ddc4441) SHA1(62ce32aaa6559992fd48761b319963f89d62971b) )
	ROM_LOAD16_BYTE( "pakrat_gfx_bank6_pakspi_hi.bin", 0x30001, 0x04000, CRC(2a48381b) SHA1(1f0fb3645917113d73b0f82020943ba8de17c2ff) )
	ROM_LOAD16_BYTE( "pakrat_gfx_bank7_packrat_lo.bin", 0x38000, 0x04000, CRC(2c9163e5) SHA1(5c921483ffb6c6597970a0569115e039b2cba662) )
	ROM_LOAD16_BYTE( "pakrat_gfx_bank7_packrat_hi.bin", 0x38001, 0x04000, CRC(fb302123) SHA1(7a3991df73d94160a139c182d07be47652489dcc) )
	ROM_LOAD16_BYTE( "pakrat_gfx_bank8_stooj_lo.bin", 0x40000, 0x04000, CRC(262c0f46) SHA1(4715b283967923f00b275339db59d4cdc1ed1627) )
	ROM_LOAD16_BYTE( "pakrat_gfx_bank8_stooj_hi.bin", 0x40001, 0x04000, CRC(c0296f76) SHA1(9acec6fe873352f17a53846796f8d7057aceac78) )
	ROM_LOAD16_BYTE( "pakrat_gfx_bank9_obj_lo.bin", 0x48000, 0x04000, CRC(2fc468e6) SHA1(a250228ee0e718148627abff22b39764e5e63cf2) )
	ROM_LOAD16_BYTE( "pakrat_gfx_bank9_obj_hi.bin", 0x48001, 0x04000, CRC(83544432) SHA1(575c318357afffbf4bbfe64ecf6470d9bb88b47a) )

	// Not dumped from chips. Rebuilt by Dutchman2000 from Atari's artwork files
	ROM_REGION( 0x80000, "playfield", ROMREGION_ERASE00 )
	ROM_LOAD16_BYTE( "pakrat_pf_rom02_sewer_lo.bin", 0x10000, 0x04000, CRC(64c2406e) SHA1(c01c69fbe60853c6c39c16dde832773b61cd78cd) )
	ROM_LOAD16_BYTE( "pakrat_pf_rom02_sewer_hi.bin", 0x10001, 0x04000, CRC(8fb51b80) SHA1(e328520ddfd9048c0b435c2bd783928e70428507) )
	ROM_LOAD16_BYTE( "pakrat_pf_rom03_sewer_lo.bin", 0x18000, 0x04000, CRC(b32af37f) SHA1(6f643cda5e59ee52bc547ec747fdd4e19b71505d) )
	ROM_LOAD16_BYTE( "pakrat_pf_rom03_sewer_hi.bin", 0x18001, 0x04000, CRC(cea90ba0) SHA1(f4814bc89ce0a9079ad296cfbb8e4aba0b276eef) )
	ROM_LOAD16_BYTE( "pakrat_pf_rom04_sewer_lo.bin", 0x20000, 0x04000, CRC(58d3d974) SHA1(e7d67fee7c1121be545833dd475d02047bf1a8f0) )
	ROM_LOAD16_BYTE( "pakrat_pf_rom04_sewer_hi.bin", 0x20001, 0x04000, CRC(4878348c) SHA1(33bbfaba3edbf5a6c559a5d58ef54c46f390aa94) )
	ROM_LOAD16_BYTE( "pakrat_pf_rom05_sewer_lo.bin", 0x28000, 0x04000, CRC(62509fef) SHA1(9de14e6f344be63fd91894773e9bb7017dd3c65c) )
	ROM_LOAD16_BYTE( "pakrat_pf_rom05_sewer_hi.bin", 0x28001, 0x04000, CRC(5120acbf) SHA1(a6fafcdbe4ecf8e21c61341f286fa7376c40fd0e) )
	ROM_LOAD16_BYTE( "pakrat_pf_rom06_tree_lo.bin", 0x30000, 0x04000, CRC(bbcc02c8) SHA1(4d5824a87449374966674b37e427798816b5ab0e) )
	ROM_LOAD16_BYTE( "pakrat_pf_rom06_tree_hi.bin", 0x30001, 0x04000, CRC(ee1d37fe) SHA1(456b39fdc646be61cc986d96042b5e85615aec6d) )
	ROM_LOAD16_BYTE( "pakrat_pf_rom07_tree_lo.bin", 0x38000, 0x04000, CRC(cc539314) SHA1(4d32df367d535e7d8ca39c30bcb61fc24484c47d) )
	ROM_LOAD16_BYTE( "pakrat_pf_rom07_tree_hi.bin", 0x38001, 0x04000, CRC(72069eec) SHA1(b6386d6f480d96f7ad82a11bc9ef81afbcafb0a7) )
	ROM_LOAD16_BYTE( "pakrat_pf_rom08_tree_lo.bin", 0x40000, 0x04000, CRC(d94f76b2) SHA1(c2c1a026d46cb8d4a830fdaf50c3d56031053c22) )
	ROM_LOAD16_BYTE( "pakrat_pf_rom08_tree_hi.bin", 0x40001, 0x04000, CRC(919fb8c6) SHA1(035c637fcd8d8c73dbaccad08e2f857226983d8b) )
	ROM_LOAD16_BYTE( "pakrat_pf_rom09_tree_lo.bin", 0x48000, 0x04000, CRC(1eeac93c) SHA1(cd9571fc1eda4f60d987dd90dcff779ec57c6f40) )
	ROM_LOAD16_BYTE( "pakrat_pf_rom09_tree_hi.bin", 0x48001, 0x04000, CRC(c0a3d459) SHA1(90fca92ad271ad0587817791dd462e6a002c3d20) )
	ROM_LOAD16_BYTE( "pakrat_pf_rom10_junk_lo.bin", 0x50000, 0x04000, CRC(dd38ce64) SHA1(618702566015d065d7e2f58695151db511960bac) )
	ROM_LOAD16_BYTE( "pakrat_pf_rom10_junk_hi.bin", 0x50001, 0x04000, CRC(6b76b890) SHA1(64985b9a825beb9242d6e928f515ddef564690a2) )
	ROM_LOAD16_BYTE( "pakrat_pf_rom11_junk_lo.bin", 0x58000, 0x04000, CRC(339fcd0b) SHA1(7307a0ce06b392734c8253269f089439172d3f46) )
	ROM_LOAD16_BYTE( "pakrat_pf_rom11_junk_hi.bin", 0x58001, 0x04000, CRC(a163e848) SHA1(7fa9915c8af1b04028677b078a534802dd8f05c7) )
ROM_END

ROM_START( peterpakta )
	ROM_REGION16_LE( 0x20000, "maincpu", 0 )
	ROM_LOAD16_BYTE( "pakrat_may11_rom0_lo.bin", 0x08000, 0x04000, CRC(882cc19f) SHA1(7631d4d7d0533d7e77aedcd844f5b84457e9dc20) )
	ROM_LOAD16_BYTE( "pakrat_may11_rom0_hi.bin", 0x08001, 0x04000, CRC(97ca50ec) SHA1(dc95f161c15fb4d826d85f9949c9577e7418d413) )
	ROM_LOAD16_BYTE( "pakrat_may11_rom1_lo.bin", 0x10000, 0x04000, CRC(193190f2) SHA1(7dc08d41ac5315ddd5aaeee3f879541d25931c30) )
	ROM_LOAD16_BYTE( "pakrat_may11_rom1_hi.bin", 0x10001, 0x04000, CRC(0e7942cc) SHA1(f5016830046fa8d8b5d0dccdf8f278ba2eba8799) )

	ROM_REGION( 0x10000, "audiocpu", 0 )
	ROM_LOAD( "pakaudio-4k.bin", 0x04000, 0x04000, CRC(61b5ecaa) SHA1(22eedb837a09d8adb54310cc1479d38ccac0d36d) )
	ROM_LOAD( "pakaudio-8k.bin", 0x08000, 0x04000, CRC(aeabb55a) SHA1(3e3558ac3b580b9dff0c21c525797a963cf32eaa) )
	ROM_LOAD( "pakaudio-ck.bin", 0x0c000, 0x04000, CRC(34a0442b) SHA1(8e4a7e899209a2030b94986bb247942f516716a0) )

	ROM_REGION( 0x1000, "alpha", 0 )
	ROM_LOAD( "pakrat_alpha_numeric.bin", 0x00000, 0x01000, CRC(4efea8f4) SHA1(5296d28c6a6238ebd50a0d226c927492aef2292d) )

	ROM_REGION16_LE( 0x80000, "sprites", ROMREGION_ERASE00 )
	ROM_LOAD16_BYTE( "pakrat_gfx_bank0_walk_lo.bin", 0x00000, 0x04000, CRC(357863e4) SHA1(3f82a98a8c12c2a306455a0926de500a54b06b3d) )
	ROM_LOAD16_BYTE( "pakrat_gfx_bank0_walk_hi.bin", 0x00001, 0x04000, CRC(5ddac992) SHA1(29a51eefd5025ae302ea7b58956fdcbc6364febc) )
	ROM_LOAD16_BYTE( "pakrat_gfx_bank1_actn0_lo.bin", 0x08000, 0x04000, CRC(4efe7e31) SHA1(ee5bf301df2b2cae08197d6636ceb5a0efe0ec78) )
	ROM_LOAD16_BYTE( "pakrat_gfx_bank1_actn0_hi.bin", 0x08001, 0x04000, CRC(91dbf695) SHA1(e88aa92c19a720536a7e10a4217fafa6ad51a952) )
	ROM_LOAD16_BYTE( "pakrat_gfx_bank2_actn1_lo.bin", 0x10000, 0x04000, CRC(f0265530) SHA1(807b6f026ccf28e142fc9d2d0dec4052474965d4) )
	ROM_LOAD16_BYTE( "pakrat_gfx_bank2_actn1_hi.bin", 0x10001, 0x04000, CRC(a7863c21) SHA1(cb04aaf7c70fa7f5e1cd015f7a16c544ec863358) )
	ROM_LOAD16_BYTE( "pakrat_gfx_bank3_pakall_lo.bin", 0x18000, 0x04000, CRC(8ad92683) SHA1(7c751122bf7d0c37d105dfbfb248484156fbda44) )
	ROM_LOAD16_BYTE( "pakrat_gfx_bank3_pakall_hi.bin", 0x18001, 0x04000, CRC(e97c800a) SHA1(b4f7c286a9a13841e60b5137650db72c6476fb09) )
	ROM_LOAD16_BYTE( "pakrat_gfx_bank4_tough_lo.bin", 0x20000, 0x04000, CRC(bd4d4421) SHA1(8b1d24b0a4654ac95bd8c7aa34570d3cfcdbef42) )
	ROM_LOAD16_BYTE( "pakrat_gfx_bank4_tough_hi.bin", 0x20001, 0x04000, CRC(7252b9a2) SHA1(f83d8bf1eb164954fc3d0c9b46302c196b96e6a2) )
	ROM_LOAD16_BYTE( "pakrat_gfx_bank5_buldog_lo.bin", 0x28000, 0x04000, CRC(660733fb) SHA1(2cbf521ec1c92a6c967681c081cd99c516ca74b9) )
	ROM_LOAD16_BYTE( "pakrat_gfx_bank5_buldog_hi.bin", 0x28001, 0x04000, CRC(16546ef0) SHA1(2bc9e8d18c0794bf19f92327da2e820056aa5f4d) )
	ROM_LOAD16_BYTE( "pakrat_gfx_bank6_pakspi_lo.bin", 0x30000, 0x04000, CRC(1ddc4441) SHA1(62ce32aaa6559992fd48761b319963f89d62971b) )
	ROM_LOAD16_BYTE( "pakrat_gfx_bank6_pakspi_hi.bin", 0x30001, 0x04000, CRC(2a48381b) SHA1(1f0fb3645917113d73b0f82020943ba8de17c2ff) )
	ROM_LOAD16_BYTE( "pakrat_gfx_bank7_packrat_lo.bin", 0x38000, 0x04000, CRC(2c9163e5) SHA1(5c921483ffb6c6597970a0569115e039b2cba662) )
	ROM_LOAD16_BYTE( "pakrat_gfx_bank7_packrat_hi.bin", 0x38001, 0x04000, CRC(fb302123) SHA1(7a3991df73d94160a139c182d07be47652489dcc) )
	ROM_LOAD16_BYTE( "pakrat_gfx_bank8_stooj_lo.bin", 0x40000, 0x04000, CRC(262c0f46) SHA1(4715b283967923f00b275339db59d4cdc1ed1627) )
	ROM_LOAD16_BYTE( "pakrat_gfx_bank8_stooj_hi.bin", 0x40001, 0x04000, CRC(c0296f76) SHA1(9acec6fe873352f17a53846796f8d7057aceac78) )
	ROM_LOAD16_BYTE( "pakrat_gfx_bank9_obj_lo.bin", 0x48000, 0x04000, CRC(2fc468e6) SHA1(a250228ee0e718148627abff22b39764e5e63cf2) )
	ROM_LOAD16_BYTE( "pakrat_gfx_bank9_obj_hi.bin", 0x48001, 0x04000, CRC(83544432) SHA1(575c318357afffbf4bbfe64ecf6470d9bb88b47a) )

	// Not dumped from chips. Rebuilt by Dutchman2000 from Atari's artwork files
	ROM_REGION( 0x80000, "playfield", ROMREGION_ERASE00 )
	ROM_LOAD16_BYTE( "pakrat_pf_rom02_sewer_lo.bin", 0x10000, 0x04000, CRC(64c2406e) SHA1(c01c69fbe60853c6c39c16dde832773b61cd78cd) )
	ROM_LOAD16_BYTE( "pakrat_pf_rom02_sewer_hi.bin", 0x10001, 0x04000, CRC(8fb51b80) SHA1(e328520ddfd9048c0b435c2bd783928e70428507) )
	ROM_LOAD16_BYTE( "pakrat_pf_rom03_sewer_lo.bin", 0x18000, 0x04000, CRC(b32af37f) SHA1(6f643cda5e59ee52bc547ec747fdd4e19b71505d) )
	ROM_LOAD16_BYTE( "pakrat_pf_rom03_sewer_hi.bin", 0x18001, 0x04000, CRC(cea90ba0) SHA1(f4814bc89ce0a9079ad296cfbb8e4aba0b276eef) )
	ROM_LOAD16_BYTE( "pakrat_pf_rom04_sewer_lo.bin", 0x20000, 0x04000, CRC(58d3d974) SHA1(e7d67fee7c1121be545833dd475d02047bf1a8f0) )
	ROM_LOAD16_BYTE( "pakrat_pf_rom04_sewer_hi.bin", 0x20001, 0x04000, CRC(4878348c) SHA1(33bbfaba3edbf5a6c559a5d58ef54c46f390aa94) )
	ROM_LOAD16_BYTE( "pakrat_pf_rom05_sewer_lo.bin", 0x28000, 0x04000, CRC(62509fef) SHA1(9de14e6f344be63fd91894773e9bb7017dd3c65c) )
	ROM_LOAD16_BYTE( "pakrat_pf_rom05_sewer_hi.bin", 0x28001, 0x04000, CRC(5120acbf) SHA1(a6fafcdbe4ecf8e21c61341f286fa7376c40fd0e) )
	ROM_LOAD16_BYTE( "pakrat_pf_rom06_tree_lo.bin", 0x30000, 0x04000, CRC(bbcc02c8) SHA1(4d5824a87449374966674b37e427798816b5ab0e) )
	ROM_LOAD16_BYTE( "pakrat_pf_rom06_tree_hi.bin", 0x30001, 0x04000, CRC(ee1d37fe) SHA1(456b39fdc646be61cc986d96042b5e85615aec6d) )
	ROM_LOAD16_BYTE( "pakrat_pf_rom07_tree_lo.bin", 0x38000, 0x04000, CRC(cc539314) SHA1(4d32df367d535e7d8ca39c30bcb61fc24484c47d) )
	ROM_LOAD16_BYTE( "pakrat_pf_rom07_tree_hi.bin", 0x38001, 0x04000, CRC(72069eec) SHA1(b6386d6f480d96f7ad82a11bc9ef81afbcafb0a7) )
	ROM_LOAD16_BYTE( "pakrat_pf_rom08_tree_lo.bin", 0x40000, 0x04000, CRC(d94f76b2) SHA1(c2c1a026d46cb8d4a830fdaf50c3d56031053c22) )
	ROM_LOAD16_BYTE( "pakrat_pf_rom08_tree_hi.bin", 0x40001, 0x04000, CRC(919fb8c6) SHA1(035c637fcd8d8c73dbaccad08e2f857226983d8b) )
	ROM_LOAD16_BYTE( "pakrat_pf_rom09_tree_lo.bin", 0x48000, 0x04000, CRC(1eeac93c) SHA1(cd9571fc1eda4f60d987dd90dcff779ec57c6f40) )
	ROM_LOAD16_BYTE( "pakrat_pf_rom09_tree_hi.bin", 0x48001, 0x04000, CRC(c0a3d459) SHA1(90fca92ad271ad0587817791dd462e6a002c3d20) )
	ROM_LOAD16_BYTE( "pakrat_pf_rom10_junk_lo.bin", 0x50000, 0x04000, CRC(dd38ce64) SHA1(618702566015d065d7e2f58695151db511960bac) )
	ROM_LOAD16_BYTE( "pakrat_pf_rom10_junk_hi.bin", 0x50001, 0x04000, CRC(6b76b890) SHA1(64985b9a825beb9242d6e928f515ddef564690a2) )
	ROM_LOAD16_BYTE( "pakrat_pf_rom11_junk_lo.bin", 0x58000, 0x04000, CRC(339fcd0b) SHA1(7307a0ce06b392734c8253269f089439172d3f46) )
	ROM_LOAD16_BYTE( "pakrat_pf_rom11_junk_hi.bin", 0x58001, 0x04000, CRC(a163e848) SHA1(7fa9915c8af1b04028677b078a534802dd8f05c7) )
ROM_END

} // anonymous namespace


//    YEAR  NAME        PARENT     MACHINE      INPUT        STATE              INIT        ROT   COMPANY  FULLNAME                                         FLAGS
GAME( 1984, peterpakt,  0,         packrat_t11, packrat_t11, packrat_t11_state, empty_init, ROT0, "Atari", "Peter Pack Rat (T-11 prototype, June 1, 1984)", MACHINE_IMPERFECT_GRAPHICS | MACHINE_IMPERFECT_SOUND | MACHINE_SUPPORTS_SAVE )
GAME( 1984, peterpakta, peterpakt, packrat_t11, packrat_t11, packrat_t11_state, empty_init, ROT0, "Atari", "Peter Pack Rat (T-11 prototype, May 11, 1984)", MACHINE_IMPERFECT_GRAPHICS | MACHINE_IMPERFECT_SOUND | MACHINE_SUPPORTS_SAVE )
