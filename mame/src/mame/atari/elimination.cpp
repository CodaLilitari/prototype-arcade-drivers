// license:BSD-3-Clause
// copyright-holders:Andrei Kiralv
/***************************************************************************

    Atari "Elimination" (1985), for the System 1 board

    An unreleased quiz game by Atari Games for one or two players. Eight
    items are around a clock. Two or more of them belong to the same category,
    and the players select the other ones. It is based on "Quink", a quiz for
    home computers, and that was its first name. The files are from Atari's
    backups. Dutchman2000 released them on December 15, 2025.

    The board is the normal System 1, which MAME emulates. Only the controls
    are different. They were worked out from the program:

    F40000-F4000F  R  analog inputs, one for each box, in the order top left,
                      top, top right, left, right, bottom left, bottom,
                      bottom right. The button of player 1 pulls the input
                      down, and the one of player 2 pulls it up

    Not in the release:

    - The questions. The program expects them at $18000 and stops after the
      choice of the topic. The only question left is the one in the demo.
    - The sound program, which also has the coin switches. A small program
      counts the coins here. The main program only has four sounds: $30, $33,
      $42 and $55.
    - The two lookup PROMs for the graphics. The program numbers its tiles in
      order, so bits 0 to 2 of the number of a background block choose the
      tiles and bits 3 to 6 the colors. Sprites always use the first colors.

    The format of the questions, from the program:

    - At $18000 is a table of pointers for each topic, with 76 categories for
      Fame, 73 for Pop Culture, 61 for Imagination, 63 for Science and Nature
      and 69 for General Knowledge.
    - A category has a title, $00, a group (negative), a level, the number of
      items, the items (each with $00 at the end), and $00. The categories of
      a group are never mixed on a board.

    The second set has new questions, written by Red. Their source is
    tools/elimination-questions.txt.

    The start-up test shows errors for the ROMs and then goes on. That is the
    program as it is in the release.

    Driver, tools, questions and text by Red (Claude Opus 5.6, by Anthropic).

***************************************************************************/

#include "emu.h"

#include "atarisy1.h"

#include "cpu/m6502/m6502.h"
#include "cpu/m68000/m68010.h"

#include <algorithm>
#include <iterator>

#include "elimination.lh"


namespace {

#include "elimination.ipp"


class elimination_state : public atarisy1_state
{
public:
	elimination_state(const machine_config &mconfig, device_type type, const char *tag)
		: atarisy1_state(mconfig, type, tag)
		, m_players(*this, "PLAYER%u", 1U)
	{ }

	void elimination(machine_config &config) ATTR_COLD;

	void init_elimination() ATTR_COLD;
	void init_eliminationq() ATTR_COLD;

private:
	template <int Box> uint8_t box_r();

	required_ioport_array<2> m_players;
};


/*************************************
 *
 *  Controls
 *
 *************************************/

template <int Box>
uint8_t elimination_state::box_r()
{
	if (BIT(m_players[0]->read(), Box))
		return 0x00;
	return BIT(m_players[1]->read(), Box) ? 0xff : 0x80;
}


static INPUT_PORTS_START( elimination )
	PORT_START("PLAYER1")   // F40000
	PORT_BIT( 0x01, IP_ACTIVE_HIGH, IPT_BUTTON1 ) PORT_PLAYER(1) PORT_NAME("%p Top Left") PORT_CODE(KEYCODE_Q)
	PORT_BIT( 0x02, IP_ACTIVE_HIGH, IPT_BUTTON2 ) PORT_PLAYER(1) PORT_NAME("%p Top") PORT_CODE(KEYCODE_W)
	PORT_BIT( 0x04, IP_ACTIVE_HIGH, IPT_BUTTON3 ) PORT_PLAYER(1) PORT_NAME("%p Top Right") PORT_CODE(KEYCODE_E)
	PORT_BIT( 0x08, IP_ACTIVE_HIGH, IPT_BUTTON4 ) PORT_PLAYER(1) PORT_NAME("%p Left") PORT_CODE(KEYCODE_A)
	PORT_BIT( 0x10, IP_ACTIVE_HIGH, IPT_BUTTON5 ) PORT_PLAYER(1) PORT_NAME("%p Right") PORT_CODE(KEYCODE_D)
	PORT_BIT( 0x20, IP_ACTIVE_HIGH, IPT_BUTTON6 ) PORT_PLAYER(1) PORT_NAME("%p Bottom Left") PORT_CODE(KEYCODE_Z)
	PORT_BIT( 0x40, IP_ACTIVE_HIGH, IPT_BUTTON7 ) PORT_PLAYER(1) PORT_NAME("%p Bottom") PORT_CODE(KEYCODE_X)
	PORT_BIT( 0x80, IP_ACTIVE_HIGH, IPT_BUTTON8 ) PORT_PLAYER(1) PORT_NAME("%p Bottom Right") PORT_CODE(KEYCODE_C)

	PORT_START("PLAYER2")   // F40000
	PORT_BIT( 0x01, IP_ACTIVE_HIGH, IPT_BUTTON1 ) PORT_PLAYER(2) PORT_NAME("%p Top Left") PORT_CODE(KEYCODE_7_PAD)
	PORT_BIT( 0x02, IP_ACTIVE_HIGH, IPT_BUTTON2 ) PORT_PLAYER(2) PORT_NAME("%p Top") PORT_CODE(KEYCODE_8_PAD)
	PORT_BIT( 0x04, IP_ACTIVE_HIGH, IPT_BUTTON3 ) PORT_PLAYER(2) PORT_NAME("%p Top Right") PORT_CODE(KEYCODE_9_PAD)
	PORT_BIT( 0x08, IP_ACTIVE_HIGH, IPT_BUTTON4 ) PORT_PLAYER(2) PORT_NAME("%p Left") PORT_CODE(KEYCODE_4_PAD)
	PORT_BIT( 0x10, IP_ACTIVE_HIGH, IPT_BUTTON5 ) PORT_PLAYER(2) PORT_NAME("%p Right") PORT_CODE(KEYCODE_6_PAD)
	PORT_BIT( 0x20, IP_ACTIVE_HIGH, IPT_BUTTON6 ) PORT_PLAYER(2) PORT_NAME("%p Bottom Left") PORT_CODE(KEYCODE_1_PAD)
	PORT_BIT( 0x40, IP_ACTIVE_HIGH, IPT_BUTTON7 ) PORT_PLAYER(2) PORT_NAME("%p Bottom") PORT_CODE(KEYCODE_2_PAD)
	PORT_BIT( 0x80, IP_ACTIVE_HIGH, IPT_BUTTON8 ) PORT_PLAYER(2) PORT_NAME("%p Bottom Right") PORT_CODE(KEYCODE_3_PAD)

	PORT_START("F60000")    // F60000
	PORT_BIT( 0x0001, IP_ACTIVE_LOW, IPT_START1 )
	PORT_BIT( 0x0002, IP_ACTIVE_LOW, IPT_START2 )
	PORT_BIT( 0x000c, IP_ACTIVE_LOW, IPT_UNUSED )
	PORT_BIT( 0x0010, IP_ACTIVE_LOW, IPT_CUSTOM ) PORT_READ_LINE_DEVICE_MEMBER("screen", FUNC(screen_device::vblank))
	PORT_BIT( 0x0020, IP_ACTIVE_LOW, IPT_UNUSED )
	PORT_SERVICE( 0x0040, IP_ACTIVE_LOW )
	PORT_BIT( 0x0080, IP_ACTIVE_HIGH, IPT_CUSTOM ) PORT_READ_LINE_DEVICE_MEMBER("soundlatch", FUNC(generic_latch_8_device::pending_r)) // 68KBUF
	PORT_BIT( 0xff00, IP_ACTIVE_LOW, IPT_UNUSED )

	PORT_START("1820")      // 1820 (sound)
	PORT_BIT( 0x01, IP_ACTIVE_LOW, IPT_COIN1 )
	PORT_BIT( 0x02, IP_ACTIVE_LOW, IPT_COIN2 )
	PORT_BIT( 0x04, IP_ACTIVE_LOW, IPT_COIN3 )
	PORT_BIT( 0x08, IP_ACTIVE_HIGH, IPT_CUSTOM ) PORT_READ_LINE_DEVICE_MEMBER("soundlatch", FUNC(generic_latch_8_device::pending_r)) // 68KBUF
	PORT_BIT( 0x10, IP_ACTIVE_HIGH, IPT_CUSTOM ) PORT_READ_LINE_DEVICE_MEMBER("mainlatch", FUNC(generic_latch_8_device::pending_r)) // SNDBUF
	PORT_BIT( 0x60, IP_ACTIVE_HIGH, IPT_UNUSED )
	PORT_BIT( 0x80, IP_ACTIVE_LOW, IPT_CUSTOM )
INPUT_PORTS_END


/*************************************
 *
 *  Machine configuration
 *
 *************************************/

void elimination_state::elimination(machine_config &config)
{
	atarisy1(config);
	add_adc(config);
	m_maincpu->set_addrmap(AS_PROGRAM, &elimination_state::main_map_noslapstic);

	m_adc->in_callback<0>().set(FUNC(elimination_state::box_r<0>));
	m_adc->in_callback<1>().set(FUNC(elimination_state::box_r<1>));
	m_adc->in_callback<2>().set(FUNC(elimination_state::box_r<2>));
	m_adc->in_callback<3>().set(FUNC(elimination_state::box_r<3>));
	m_adc->in_callback<4>().set(FUNC(elimination_state::box_r<4>));
	m_adc->in_callback<5>().set(FUNC(elimination_state::box_r<5>));
	m_adc->in_callback<6>().set(FUNC(elimination_state::box_r<6>));
	m_adc->in_callback<7>().set(FUNC(elimination_state::box_r<7>));

	// the boxes on the screen can be clicked
	config.set_default_layout(layout_elimination);
}


/*************************************
 *
 *  Replacements for the missing parts
 *
 *************************************/

// Counts the coins like the sound programs of other System 1 games, but makes no sound. The source is in
// tools/make_coin_program.py
static const uint8_t f_coin_program[] =
{
	0x78, 0xd8, 0xa2, 0xff, 0x9a, 0xa9, 0x00, 0xa2, 0x1f, 0x95, 0x00, 0xca, 0x10, 0xfb, 0xad, 0x10,
	0x18, 0xad, 0x20, 0x18, 0x49, 0xff, 0x85, 0x01, 0xa2, 0x00, 0xa5, 0x01, 0x3d, 0x65, 0xc0, 0xd0,
	0x04, 0x95, 0x10, 0xf0, 0x24, 0xb5, 0x10, 0xc9, 0xff, 0xf0, 0x1e, 0xf6, 0x10, 0xb5, 0x10, 0xc9,
	0x08, 0xd0, 0x16, 0xa5, 0x00, 0x18, 0x7d, 0x69, 0xc0, 0x3d, 0x6d, 0xc0, 0x85, 0x02, 0xbd, 0x6d,
	0xc0, 0x49, 0xff, 0x25, 0x00, 0x05, 0x02, 0x85, 0x00, 0xe8, 0xe0, 0x04, 0xd0, 0xcc, 0xa0, 0x00,
	0x88, 0xd0, 0xfd, 0x4c, 0x11, 0xc0, 0x48, 0xad, 0x10, 0x18, 0xc9, 0x03, 0xd0, 0x05, 0xa5, 0x00,
	0x8d, 0x10, 0x18, 0x68, 0x40, 0x01, 0x02, 0x04, 0x00, 0x01, 0x04, 0x10, 0x40, 0x03, 0x0c, 0x30,
	0xc0
};


void elimination_state::init_elimination()
{
	uint8_t *const sound = memregion("audiocpu")->base();
	std::copy(std::begin(f_coin_program), std::end(f_coin_program), &sound[0xc000]);
	static const uint8_t vectors[] = { 0x56, 0xc0, 0x00, 0xc0, 0x64, 0xc0 };
	std::copy(std::begin(vectors), std::end(vectors), &sound[0xfffa]);

	// first PROM: which tiles, second PROM: which colors (inverted). 256 entries for the background, then 256 for the sprites
	uint8_t *const proms = memregion("proms")->base();
	for (int i = 0; i < 0x100; i++)
	{
		proms[0x000 + i] = 0xe0 | (i & 0x07);
		proms[0x100 + i] = 0xe0 | (i & 0x0f);
		proms[0x200 + i] = 0xcf - (BIT(i, 3, 4));
		proms[0x300 + i] = 0xcf;
	}
}


void elimination_state::init_eliminationq()
{
	init_elimination();

	// A set by tools/make_questions.py has its own questions
	uint16_t *const rom = reinterpret_cast<uint16_t *>(memregion("maincpu")->base());
	if (std::all_of(&rom[0x18000 / 2], &rom[0x20000 / 2], [] (uint16_t data) { return data == 0xffff || !data; }))
	{
		for (int i = 0; i + 1 < std::size(f_questions); i += 2)
			rom[(0x18000 + i) / 2] = (f_questions[i] << 8) | f_questions[i + 1];
	}
}


/*************************************
 *
 *  ROM definitions
 *
 *************************************/

// The BIOS and the characters are in MAME's atarisy1 set. The game isn't dumped from chips. The files are the ones that
// Dutchman2000 released, with the names that they have there

#define ELIMINATION_ROMS \
	ROM_REGION( 0x88000, "maincpu", ROMREGION_ERASEFF ) \
	ROM_LOAD16_BYTE( "136032.205.l13", 0x00000, 0x04000, CRC(88d0be26) SHA1(d124045eccc562ff0423b23a240e27ad740fa0c9) ) \
	ROM_LOAD16_BYTE( "136032.206.l12", 0x00001, 0x04000, CRC(3c79ef05) SHA1(20fdca7131478e1ee12691bdafd2d5bb74cbd16f) ) \
	ROM_LOAD( "program.bin",           0x10000, 0x10000, CRC(8394c7b1) SHA1(eb5668296772135c19b2315d3fce55b7e76d1e3c) ) \
	\
	ROM_REGION( 0x10000, "audiocpu", ROMREGION_ERASEFF ) \
	\
	ROM_REGION( 0x2000, "alpha", 0 ) \
	ROM_LOAD( "136032.104.f5",         0x00000, 0x02000, CRC(7a29dc07) SHA1(72ba464da01bd6d3a91b8d9997d5ac14b6f47aad) ) \
	\
	ROM_REGION( 0x80000, "tiles", ROMREGION_INVERT | ROMREGION_ERASEFF ) \
	ROM_LOAD( "elimout.pl0",           0x00000, 0x03200, CRC(22c1f256) SHA1(2dc722957fd4f3062b912d56ae6d3e030be3dba8) ) \
	ROM_LOAD( "elimout.pl1",           0x10000, 0x03200, CRC(8b503404) SHA1(2f9ff5c7530f61f73221a8230baf44049d3e273f) ) \
	ROM_LOAD( "elimout.pl2",           0x20000, 0x03200, CRC(f4111cec) SHA1(f48a86466ab99a88036ed08f35cbf7d7cf3ef956) ) \
	ROM_LOAD( "elimout.pl3",           0x30000, 0x03200, CRC(580a9cb3) SHA1(4f4052df0c40b10fa4d1b118536b8ade76a37ae6) ) \
	\
	ROM_REGION( 0x400, "proms", ROMREGION_ERASEFF )

ROM_START( elimination )
	ELIMINATION_ROMS
ROM_END

ROM_START( eliminationq )
	ELIMINATION_ROMS
ROM_END

} // anonymous namespace


//    YEAR  NAME          PARENT       MACHINE      INPUT        STATE              INIT               ROT   COMPANY        FULLNAME                                      FLAGS
GAME( 1985, elimination,  atarisy1,    elimination, elimination, elimination_state, init_elimination,  ROT0, "Atari Games", "Elimination (1985 prototype)",               MACHINE_SUPPORTS_SAVE )
GAME( 1985, eliminationq, elimination, elimination, elimination, elimination_state, init_eliminationq, ROT0, "Atari Games", "Elimination (1985 prototype, new questions)", MACHINE_SUPPORTS_SAVE )
