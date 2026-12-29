#pragma once

enum {
	/* Command byte 0x36 selects the GC9A01A memory access register so
	   the controller can map incoming pixels to physical screen positions. */
	MEMORY_ACCESS_CONTROL = 0x36,
	/* This register takes one data byte because it packs direction and
	   color order into individual bits. The stream uses this count to
	   locate the next command. */
	MEMORY_ACCESS_BYTES = 1,
	/* Bit 3 selects blue, green, red order to match the panel wiring
	   while leaving both hardware axes in their original directions. */
	PANEL_BGR = 0x08,
	/* Both axes span 240 pixels on this square controller memory. */
	SIDE = 240,
	/* Two bytes hold the five red, six green and five blue bits. */
	BYTES = 2,
	/* Use 20 MHz for conservative timing on the onboard SPI traces. */
	CLOCK_HZ = 20000000,
	/* Hold reset low for 20 ms to clear the controller state. */
	RESET_MS = 20,
	/* Allow 120 ms for reset and sleep exit before further commands. */
	SETTLE_MS = 120,
	/* Update the countdown five times per second between touch events. */
	MENU_MS = 200,
	/* Convert the monotonic clock from microseconds to milliseconds. */
	US_PER_MS = 1000,
	/* Hold each sample for three seconds to allow visual comparison. */
	FRAME_MS = 3000,
	/* Allow five seconds between valid shunt reports before warning that
	   displayed measurements may be outdated. */
	LINK_TIMEOUT_MS = 5000,
};

enum {
	/* Complete the enable pair after FEh to allow internal commands. The panel
	   also sends this command alone before the pair as part of its startup sequence. */
	INTER_REGISTER_ENABLE_2 = 0xef,
	/* The 0xef command carries 0 payload bytes so the reader can locate the next command. */
	INTER_REGISTER_ENABLE_2_BYTES = 0,
	/* Address 0xeb selects the unlock setting register for the panel startup settings. */
	PANEL_ACCESS_SETUP = 0xeb,
	/* The 0xeb command carries 1 payload byte so the reader can locate the next command. */
	PANEL_ACCESS_SETUP_BYTES = 1,
	/* Byte 1 of register 0xeb uses 0x14 to preserve the panel vendor setting.
	   The GC9A01A command descriptions omit this field, so keep the supplied bits. */
	PANEL_ACCESS_SETUP_VALUE = 0x14,
	/* Start the internal command enable pair so the next command can unlock access. */
	INTER_REGISTER_ENABLE_1 = 0xfe,
	/* The 0xfe command carries 0 payload bytes so the reader can locate the next command. */
	INTER_REGISTER_ENABLE_1_BYTES = 0,
	/* Write address 0x84 as register 1 of the 12 consecutive panel setup writes.
	   Keep this position because the panel initialization depends on the original order. */
	PANEL_SETUP_REGISTER_1 = 0x84,
	/* The 0x84 command carries 1 payload byte so the reader can locate the next command. */
	PANEL_SETUP_REGISTER_1_BYTES = 1,
	/* Byte 1 of register 0x84 uses 0x40 to preserve the panel vendor setting.
	   The GC9A01A command descriptions omit this field, so keep the supplied bits. */
	PANEL_SETUP_REGISTER_1_VALUE = 0x40,
	/* Write address 0x85 as register 2 of the 12 consecutive panel setup writes.
	   Keep this position because the panel initialization depends on the original order. */
	PANEL_SETUP_REGISTER_2 = 0x85,
	/* The second setup register takes one byte in the panel sequence. Consume
	   that byte before reading the next address so 0xff stays payload data. */
	PANEL_SETUP_REGISTER_2_BYTES = 1,
	/* Byte 1 of register 0x85 sets all eight bits to preserve the panel startup value.
	   The GC9A01A command descriptions omit this field, so keep the supplied bits. */
	PANEL_SETUP_REGISTER_2_VALUE = 0xff,
	/* Write address 0x86 as register 3 of the 12 consecutive panel setup writes.
	   Keep this position because the panel initialization depends on the original order. */
	PANEL_SETUP_REGISTER_3 = 0x86,
	/* The 0x86 command carries 1 payload byte so the reader can locate the next command. */
	PANEL_SETUP_REGISTER_3_BYTES = 1,
	/* Byte 1 of register 0x86 uses 0xff to preserve the panel vendor setting.
	   The GC9A01A command descriptions omit this field, so keep the supplied bits. */
	PANEL_SETUP_REGISTER_3_VALUE = 0xff,
	/* Write address 0x87 as register 4 of the 12 consecutive panel setup writes.
	   Keep this position because the panel initialization depends on the original order. */
	PANEL_SETUP_REGISTER_4 = 0x87,
	/* The 0x87 command carries 1 payload byte so the reader can locate the next command. */
	PANEL_SETUP_REGISTER_4_BYTES = 1,
	/* Byte 1 of register 0x87 uses 0xff to preserve the panel vendor setting.
	   The GC9A01A command descriptions omit this field, so keep the supplied bits. */
	PANEL_SETUP_REGISTER_4_VALUE = 0xff,
	/* Write address 0x88 as register 5 of the 12 consecutive panel setup writes.
	   Keep this position because the panel initialization depends on the original order. */
	PANEL_SETUP_REGISTER_5 = 0x88,
	/* The 0x88 command carries 1 payload byte so the reader can locate the next command. */
	PANEL_SETUP_REGISTER_5_BYTES = 1,
	/* Byte 1 of register 0x88 uses 0x0a to preserve the panel vendor setting.
	   The GC9A01A command descriptions omit this field, so keep the supplied bits. */
	PANEL_SETUP_REGISTER_5_VALUE = 0x0a,
	/* Write address 0x89 as register 6 of the 12 consecutive panel setup writes.
	   Keep this position because the panel initialization depends on the original order. */
	PANEL_SETUP_REGISTER_6 = 0x89,
	/* The 0x89 command carries 1 payload byte so the reader can locate the next command. */
	PANEL_SETUP_REGISTER_6_BYTES = 1,
	/* Byte 1 of register 0x89 uses 0x21 to preserve the panel vendor setting.
	   The GC9A01A command descriptions omit this field, so keep the supplied bits. */
	PANEL_SETUP_REGISTER_6_VALUE = 0x21,
	/* Write address 0x8a as register 7 of the 12 consecutive panel setup writes.
	   Keep this position because the panel initialization depends on the original order. */
	PANEL_SETUP_REGISTER_7 = 0x8a,
	/* The 0x8a command carries 1 payload byte so the reader can locate the next command. */
	PANEL_SETUP_REGISTER_7_BYTES = 1,
	/* Byte 1 of register 0x8a uses 0 to preserve the panel vendor setting.
	   The GC9A01A command descriptions omit this field, so keep the supplied bits. */
	PANEL_SETUP_REGISTER_7_VALUE = 0,
	/* Write address 0x8b as register 8 of the 12 consecutive panel setup writes.
	   Keep this position because the panel initialization depends on the original order. */
	PANEL_SETUP_REGISTER_8 = 0x8b,
	/* The 0x8b command carries 1 payload byte so the reader can locate the next command. */
	PANEL_SETUP_REGISTER_8_BYTES = 1,
	/* Byte 1 of register 0x8b uses 0x80 to preserve the panel vendor setting.
	   The GC9A01A command descriptions omit this field, so keep the supplied bits. */
	PANEL_SETUP_REGISTER_8_VALUE = 0x80,
	/* Write address 0x8c as register 9 of the 12 consecutive panel setup writes.
	   Keep this position because the panel initialization depends on the original order. */
	PANEL_SETUP_REGISTER_9 = 0x8c,
	/* The 0x8c command carries 1 payload byte so the reader can locate the next command. */
	PANEL_SETUP_REGISTER_9_BYTES = 1,
	/* Byte 1 of register 0x8c uses 1 to preserve the panel vendor setting.
	   The GC9A01A command descriptions omit this field, so keep the supplied bits. */
	PANEL_SETUP_REGISTER_9_VALUE = 1,
	/* Write address 0x8d as register 10 of the 12 consecutive panel setup writes.
	   Keep this position because the panel initialization depends on the original order. */
	PANEL_SETUP_REGISTER_10 = 0x8d,
	/* The 0x8d command carries 1 payload byte so the reader can locate the next command. */
	PANEL_SETUP_REGISTER_10_BYTES = 1,
	/* Byte 1 of register 0x8d uses 1 to preserve the panel vendor setting.
	   The GC9A01A command descriptions omit this field, so keep the supplied bits. */
	PANEL_SETUP_REGISTER_10_VALUE = 1,
	/* Write address 0x8e as register 11 of the 12 consecutive panel setup writes.
	   Keep this position because the panel initialization depends on the original order. */
	PANEL_SETUP_REGISTER_11 = 0x8e,
	/* The 0x8e command carries 1 payload byte so the reader can locate the next command. */
	PANEL_SETUP_REGISTER_11_BYTES = 1,
	/* Byte 1 of register 0x8e uses 0xff to preserve the panel vendor setting.
	   The GC9A01A command descriptions omit this field, so keep the supplied bits. */
	PANEL_SETUP_REGISTER_11_VALUE = 0xff,
	/* Write address 0x8f as register 12 of the 12 consecutive panel setup writes.
	   Keep this position because the panel initialization depends on the original order. */
	PANEL_SETUP_REGISTER_12 = 0x8f,
	/* The 0x8f command carries 1 payload byte so the reader can locate the next command. */
	PANEL_SETUP_REGISTER_12_BYTES = 1,
	/* Byte 1 of register 0x8f uses 0xff to preserve the panel vendor setting.
	   The GC9A01A command descriptions omit this field, so keep the supplied bits. */
	PANEL_SETUP_REGISTER_12_VALUE = 0xff,
	/* Address 0xb6 selects the display function register for the panel startup settings. */
	DISPLAY_FUNCTION_CONTROL = 0xb6,
	/* The 0xb6 command carries 2 payload bytes so the reader can locate the next command. */
	DISPLAY_FUNCTION_CONTROL_BYTES = 2,
	/* Byte 1 of register 0xb6 uses 0 to preserve the panel vendor setting.
	   The GC9A01A command descriptions omit this field, so keep the supplied bits. */
	DISPLAY_FUNCTION_CONTROL_BYTE_1 = 0,
	/* Byte 2 of register 0xb6 uses 0x20 to preserve the panel vendor setting.
	   The GC9A01A command descriptions omit this field, so keep the supplied bits. */
	DISPLAY_FUNCTION_CONTROL_BYTE_2 = 0x20,
	/* Address 0x3a selects the pixel format register for the panel startup settings. */
	PIXEL_FORMAT = 0x3a,
	/* The 0x3a command carries 1 payload byte so the reader can locate the next command. */
	PIXEL_FORMAT_BYTES = 1,
	/* Select 16-bit RGB565 pixels to match the two-byte framebuffer format. */
	PIXEL_FORMAT_RGB565 = 0x05,
	/* Address 0x90 selects the vendor 90 register for the panel startup settings. */
	PANEL_REGISTER_90 = 0x90,
	/* The 0x90 command carries 4 payload bytes so the reader can locate the next command. */
	PANEL_REGISTER_90_BYTES = 4,
	/* Byte 1 of register 0x90 uses 8 to preserve the panel vendor setting.
	   The GC9A01A command descriptions omit this field, so keep the supplied bits. */
	PANEL_REGISTER_90_BYTE_1 = 8,
	/* Byte 2 of register 0x90 uses 8 to preserve the panel vendor setting.
	   The GC9A01A command descriptions omit this field, so keep the supplied bits. */
	PANEL_REGISTER_90_BYTE_2 = 8,
	/* Byte 3 of register 0x90 uses 8 to preserve the panel vendor setting.
	   The GC9A01A command descriptions omit this field, so keep the supplied bits. */
	PANEL_REGISTER_90_BYTE_3 = 8,
	/* Byte 4 of register 0x90 uses 8 to preserve the panel vendor setting.
	   The GC9A01A command descriptions omit this field, so keep the supplied bits. */
	PANEL_REGISTER_90_BYTE_4 = 8,
	/* Address 0xbd selects the vendor bd register for the panel startup settings. */
	PANEL_REGISTER_BD = 0xbd,
	/* The 0xbd command carries 1 payload byte so the reader can locate the next command. */
	PANEL_REGISTER_BD_BYTES = 1,
	/* Byte 1 of register 0xbd uses 6 to preserve the panel vendor setting.
	   The GC9A01A command descriptions omit this field, so keep the supplied bits. */
	PANEL_REGISTER_BD_VALUE = 6,
	/* Address 0xbc selects the vendor bc register for the panel startup settings. */
	PANEL_REGISTER_BC = 0xbc,
	/* The 0xbc command carries 1 payload byte so the reader can locate the next command. */
	PANEL_REGISTER_BC_BYTES = 1,
	/* Byte 1 of register 0xbc uses 0 to preserve the panel vendor setting.
	   The GC9A01A command descriptions omit this field, so keep the supplied bits. */
	PANEL_REGISTER_BC_VALUE = 0,
	/* Address 0xff selects the vendor ff register for the panel startup settings. */
	PANEL_REGISTER_FF = 0xff,
	/* The 0xff command carries 3 payload bytes so the reader can locate the next command. */
	PANEL_REGISTER_FF_BYTES = 3,
	/* Byte 1 of register 0xff uses 0x60 to preserve the panel vendor setting.
	   The GC9A01A command descriptions omit this field, so keep the supplied bits. */
	PANEL_REGISTER_FF_BYTE_1 = 0x60,
	/* Byte 2 of register 0xff uses 1 to preserve the panel vendor setting.
	   The GC9A01A command descriptions omit this field, so keep the supplied bits. */
	PANEL_REGISTER_FF_BYTE_2 = 1,
	/* Byte 3 of register 0xff uses 4 to preserve the panel vendor setting.
	   The GC9A01A command descriptions omit this field, so keep the supplied bits. */
	PANEL_REGISTER_FF_BYTE_3 = 4,
	/* Address 0xc3 selects the Power Control 2 register for the panel startup settings. */
	POWER_CONTROL_2 = 0xc3,
	/* The 0xc3 command carries 1 payload byte so the reader can locate the next command. */
	POWER_CONTROL_2_BYTES = 1,
	/* Use code 0x13 for VBP_D to retain the panel positive grayscale reference setting. */
	POWER_CONTROL_2_VBP_D = 0x13,
	/* Address 0xc4 selects the Power Control 3 register for the panel startup settings. */
	POWER_CONTROL_3 = 0xc4,
	/* The 0xc4 command carries 1 payload byte so the reader can locate the next command. */
	POWER_CONTROL_3_BYTES = 1,
	/* Use code 0x13 for VBN_D to retain the panel negative grayscale reference setting. */
	POWER_CONTROL_3_VBN_D = 0x13,
	/* Address 0xc9 selects the Power Control 4 register for the panel startup settings. */
	POWER_CONTROL_4 = 0xc9,
	/* The 0xc9 command carries 1 payload byte so the reader can locate the next command. */
	POWER_CONTROL_4_BYTES = 1,
	/* Use code 0x22 for VRH to retain the panel grayscale reference voltage adjustment. */
	POWER_CONTROL_4_VRH = 0x22,
	/* Address 0xbe selects the vendor be register for the panel startup settings. */
	PANEL_REGISTER_BE = 0xbe,
	/* The 0xbe command carries 1 payload byte so the reader can locate the next command. */
	PANEL_REGISTER_BE_BYTES = 1,
	/* Byte 1 of register 0xbe uses 0x11 to preserve the panel vendor setting.
	   The GC9A01A command descriptions omit this field, so keep the supplied bits. */
	PANEL_REGISTER_BE_VALUE = 0x11,
	/* Address 0xe1 selects the vendor e1 register for the panel startup settings. */
	PANEL_REGISTER_E1 = 0xe1,
	/* The 0xe1 command carries 2 payload bytes so the reader can locate the next command. */
	PANEL_REGISTER_E1_BYTES = 2,
	/* Byte 1 of register 0xe1 uses 0x10 to preserve the panel vendor setting.
	   The GC9A01A command descriptions omit this field, so keep the supplied bits. */
	PANEL_REGISTER_E1_BYTE_1 = 0x10,
	/* Byte 2 of register 0xe1 uses 0x0e to preserve the panel vendor setting.
	   The GC9A01A command descriptions omit this field, so keep the supplied bits. */
	PANEL_REGISTER_E1_BYTE_2 = 0x0e,
	/* Address 0xdf selects the vendor df register for the panel startup settings. */
	PANEL_REGISTER_DF = 0xdf,
	/* The 0xdf command carries 3 payload bytes so the reader can locate the next command. */
	PANEL_REGISTER_DF_BYTES = 3,
	/* Byte 1 of register 0xdf uses 0x21 to preserve the panel vendor setting.
	   The GC9A01A command descriptions omit this field, so keep the supplied bits. */
	PANEL_REGISTER_DF_BYTE_1 = 0x21,
	/* Byte 2 of register 0xdf uses 0x0c to preserve the panel vendor setting.
	   The GC9A01A command descriptions omit this field, so keep the supplied bits. */
	PANEL_REGISTER_DF_BYTE_2 = 0x0c,
	/* Byte 3 of register 0xdf uses 2 to preserve the panel vendor setting.
	   The GC9A01A command descriptions omit this field, so keep the supplied bits. */
	PANEL_REGISTER_DF_BYTE_3 = 2,
	/* Address 0xf0 selects the positive gamma first register for the panel startup settings. */
	SET_GAMMA_1 = 0xf0,
	/* The 0xf0 command carries 6 payload bytes so the reader can locate the next command. */
	SET_GAMMA_1_BYTES = 6,
	/* Byte 1 of register 0xf0 uses 0x45 to preserve the panel vendor setting.
	   The GC9A01A command descriptions omit this field, so keep the supplied bits. */
	SET_GAMMA_1_BYTE_1 = 0x45,
	/* Byte 2 of register 0xf0 uses 9 to preserve the panel vendor setting.
	   The GC9A01A command descriptions omit this field, so keep the supplied bits. */
	SET_GAMMA_1_BYTE_2 = 9,
	/* Byte 3 of register 0xf0 uses 8 to preserve the panel vendor setting.
	   The GC9A01A command descriptions omit this field, so keep the supplied bits. */
	SET_GAMMA_1_BYTE_3 = 8,
	/* Byte 4 of register 0xf0 uses 8 to preserve the panel vendor setting.
	   The GC9A01A command descriptions omit this field, so keep the supplied bits. */
	SET_GAMMA_1_BYTE_4 = 8,
	/* Byte 5 of register 0xf0 uses 0x26 to preserve the panel vendor setting.
	   The GC9A01A command descriptions omit this field, so keep the supplied bits. */
	SET_GAMMA_1_BYTE_5 = 0x26,
	/* Byte 6 of register 0xf0 uses 0x2a to preserve the panel vendor setting.
	   The GC9A01A command descriptions omit this field, so keep the supplied bits. */
	SET_GAMMA_1_BYTE_6 = 0x2a,
	/* Address 0xf1 selects the positive gamma second register for the panel startup settings. */
	SET_GAMMA_2 = 0xf1,
	/* The 0xf1 command carries 6 payload bytes so the reader can locate the next command. */
	SET_GAMMA_2_BYTES = 6,
	/* Byte 1 of register 0xf1 uses 0x43 to preserve the panel vendor setting.
	   The GC9A01A command descriptions omit this field, so keep the supplied bits. */
	SET_GAMMA_2_BYTE_1 = 0x43,
	/* Byte 2 of register 0xf1 uses 0x70 to preserve the panel vendor setting.
	   The GC9A01A command descriptions omit this field, so keep the supplied bits. */
	SET_GAMMA_2_BYTE_2 = 0x70,
	/* Byte 3 of register 0xf1 uses 0x72 to preserve the panel vendor setting.
	   The GC9A01A command descriptions omit this field, so keep the supplied bits. */
	SET_GAMMA_2_BYTE_3 = 0x72,
	/* Byte 4 of register 0xf1 uses 0x36 to preserve the panel vendor setting.
	   The GC9A01A command descriptions omit this field, so keep the supplied bits. */
	SET_GAMMA_2_BYTE_4 = 0x36,
	/* Byte 5 of register 0xf1 uses 0x37 to preserve the panel vendor setting.
	   The GC9A01A command descriptions omit this field, so keep the supplied bits. */
	SET_GAMMA_2_BYTE_5 = 0x37,
	/* Byte 6 of register 0xf1 uses 0x6f to preserve the panel vendor setting.
	   The GC9A01A command descriptions omit this field, so keep the supplied bits. */
	SET_GAMMA_2_BYTE_6 = 0x6f,
	/* Address 0xf2 selects the negative gamma first register for the panel startup settings. */
	SET_GAMMA_3 = 0xf2,
	/* The 0xf2 command carries 6 payload bytes so the reader can locate the next command. */
	SET_GAMMA_3_BYTES = 6,
	/* Byte 1 of register 0xf2 uses 0x45 to preserve the panel vendor setting.
	   The GC9A01A command descriptions omit this field, so keep the supplied bits. */
	SET_GAMMA_3_BYTE_1 = 0x45,
	/* Byte 2 of register 0xf2 uses 9 to preserve the panel vendor setting.
	   The GC9A01A command descriptions omit this field, so keep the supplied bits. */
	SET_GAMMA_3_BYTE_2 = 9,
	/* Byte 3 of register 0xf2 uses 8 to preserve the panel vendor setting.
	   The GC9A01A command descriptions omit this field, so keep the supplied bits. */
	SET_GAMMA_3_BYTE_3 = 8,
	/* Byte 4 of register 0xf2 uses 8 to preserve the panel vendor setting.
	   The GC9A01A command descriptions omit this field, so keep the supplied bits. */
	SET_GAMMA_3_BYTE_4 = 8,
	/* Byte 5 of register 0xf2 uses 0x26 to preserve the panel vendor setting.
	   The GC9A01A command descriptions omit this field, so keep the supplied bits. */
	SET_GAMMA_3_BYTE_5 = 0x26,
	/* Byte 6 of register 0xf2 uses 0x2a to preserve the panel vendor setting.
	   The GC9A01A command descriptions omit this field, so keep the supplied bits. */
	SET_GAMMA_3_BYTE_6 = 0x2a,
	/* Address 0xf3 selects the negative gamma second register for the panel startup settings. */
	SET_GAMMA_4 = 0xf3,
	/* The 0xf3 command carries 6 payload bytes so the reader can locate the next command. */
	SET_GAMMA_4_BYTES = 6,
	/* Byte 1 of register 0xf3 uses 0x43 to preserve the panel vendor setting.
	   The GC9A01A command descriptions omit this field, so keep the supplied bits. */
	SET_GAMMA_4_BYTE_1 = 0x43,
	/* Byte 2 of register 0xf3 uses 0x70 to preserve the panel vendor setting.
	   The GC9A01A command descriptions omit this field, so keep the supplied bits. */
	SET_GAMMA_4_BYTE_2 = 0x70,
	/* Byte 3 of register 0xf3 uses 0x72 to preserve the panel vendor setting.
	   The GC9A01A command descriptions omit this field, so keep the supplied bits. */
	SET_GAMMA_4_BYTE_3 = 0x72,
	/* Byte 4 of register 0xf3 uses 0x36 to preserve the panel vendor setting.
	   The GC9A01A command descriptions omit this field, so keep the supplied bits. */
	SET_GAMMA_4_BYTE_4 = 0x36,
	/* Byte 5 of register 0xf3 uses 0x37 to preserve the panel vendor setting.
	   The GC9A01A command descriptions omit this field, so keep the supplied bits. */
	SET_GAMMA_4_BYTE_5 = 0x37,
	/* Byte 6 of register 0xf3 uses 0x6f to preserve the panel vendor setting.
	   The GC9A01A command descriptions omit this field, so keep the supplied bits. */
	SET_GAMMA_4_BYTE_6 = 0x6f,
	/* Address 0xed selects the vendor ed register for the panel startup settings. */
	PANEL_REGISTER_ED = 0xed,
	/* The 0xed command carries 2 payload bytes so the reader can locate the next command. */
	PANEL_REGISTER_ED_BYTES = 2,
	/* Byte 1 of register 0xed uses 0x1b to preserve the panel vendor setting.
	   The GC9A01A command descriptions omit this field, so keep the supplied bits. */
	PANEL_REGISTER_ED_BYTE_1 = 0x1b,
	/* Byte 2 of register 0xed uses 0x0b to preserve the panel vendor setting.
	   The GC9A01A command descriptions omit this field, so keep the supplied bits. */
	PANEL_REGISTER_ED_BYTE_2 = 0x0b,
	/* Address 0xae selects the vendor ae register for the panel startup settings. */
	PANEL_REGISTER_AE = 0xae,
	/* The 0xae command carries 1 payload byte so the reader can locate the next command. */
	PANEL_REGISTER_AE_BYTES = 1,
	/* Byte 1 of register 0xae uses 0x77 to preserve the panel vendor setting.
	   The GC9A01A command descriptions omit this field, so keep the supplied bits. */
	PANEL_REGISTER_AE_VALUE = 0x77,
	/* Address 0xcd selects the vendor cd register for the panel startup settings. */
	PANEL_REGISTER_CD = 0xcd,
	/* The 0xcd command carries 1 payload byte so the reader can locate the next command. */
	PANEL_REGISTER_CD_BYTES = 1,
	/* Byte 1 of register 0xcd uses 0x63 to preserve the panel vendor setting.
	   The GC9A01A command descriptions omit this field, so keep the supplied bits. */
	PANEL_REGISTER_CD_VALUE = 0x63,
	/* Address 0x70 selects the vendor 70 register for the panel startup settings. */
	PANEL_REGISTER_70 = 0x70,
	/* The 0x70 command carries 9 payload bytes so the reader can locate the next command. */
	PANEL_REGISTER_70_BYTES = 9,
	/* Byte 1 of register 0x70 uses 7 to preserve the panel vendor setting.
	   The GC9A01A command descriptions omit this field, so keep the supplied bits. */
	PANEL_REGISTER_70_BYTE_1 = 7,
	/* Byte 2 of register 0x70 uses 7 to preserve the panel vendor setting.
	   The GC9A01A command descriptions omit this field, so keep the supplied bits. */
	PANEL_REGISTER_70_BYTE_2 = 7,
	/* Byte 3 of register 0x70 uses 4 to preserve the panel vendor setting.
	   The GC9A01A command descriptions omit this field, so keep the supplied bits. */
	PANEL_REGISTER_70_BYTE_3 = 4,
	/* Byte 4 of register 0x70 uses 0x0e to preserve the panel vendor setting.
	   The GC9A01A command descriptions omit this field, so keep the supplied bits. */
	PANEL_REGISTER_70_BYTE_4 = 0x0e,
	/* Byte 5 of register 0x70 uses 0x0f to preserve the panel vendor setting.
	   The GC9A01A command descriptions omit this field, so keep the supplied bits. */
	PANEL_REGISTER_70_BYTE_5 = 0x0f,
	/* Byte 6 of register 0x70 uses 9 to preserve the panel vendor setting.
	   The GC9A01A command descriptions omit this field, so keep the supplied bits. */
	PANEL_REGISTER_70_BYTE_6 = 9,
	/* Byte 7 of register 0x70 uses 7 to preserve the panel vendor setting.
	   The GC9A01A command descriptions omit this field, so keep the supplied bits. */
	PANEL_REGISTER_70_BYTE_7 = 7,
	/* Byte 8 of register 0x70 uses 8 to preserve the panel vendor setting.
	   The GC9A01A command descriptions omit this field, so keep the supplied bits. */
	PANEL_REGISTER_70_BYTE_8 = 8,
	/* Byte 9 of register 0x70 uses 3 to preserve the panel vendor setting.
	   The GC9A01A command descriptions omit this field, so keep the supplied bits. */
	PANEL_REGISTER_70_BYTE_9 = 3,
	/* Address 0xe8 selects the Frame Rate register for the panel startup settings. */
	FRAME_RATE = 0xe8,
	/* The 0xe8 command carries 1 payload byte so the reader can locate the next command. */
	FRAME_RATE_BYTES = 1,
	/* Use the panel setting 0x34. The low nibble selects eight-dot inversion
	   so the drive polarity alternates in groups of eight pixels. */
	FRAME_RATE_8_DOT_INVERSION = 0x34,
	/* Address 0x62 selects the vendor 62 register for the panel startup settings. */
	PANEL_REGISTER_62 = 0x62,
	/* The 0x62 command carries 12 payload bytes so the reader can locate the next command. */
	PANEL_REGISTER_62_BYTES = 12,
	/* Byte 1 of register 0x62 uses 0x18 to preserve the panel vendor setting.
	   The GC9A01A command descriptions omit this field, so keep the supplied bits. */
	PANEL_REGISTER_62_BYTE_1 = 0x18,
	/* Byte 2 of register 0x62 uses 0x0d to preserve the panel vendor setting.
	   The GC9A01A command descriptions omit this field, so keep the supplied bits. */
	PANEL_REGISTER_62_BYTE_2 = 0x0d,
	/* Byte 3 of register 0x62 uses 0x71 to preserve the panel vendor setting.
	   The GC9A01A command descriptions omit this field, so keep the supplied bits. */
	PANEL_REGISTER_62_BYTE_3 = 0x71,
	/* Byte 4 of register 0x62 uses 0xed to preserve the panel vendor setting.
	   The GC9A01A command descriptions omit this field, so keep the supplied bits. */
	PANEL_REGISTER_62_BYTE_4 = 0xed,
	/* Byte 5 of register 0x62 uses 0x70 to preserve the panel vendor setting.
	   The GC9A01A command descriptions omit this field, so keep the supplied bits. */
	PANEL_REGISTER_62_BYTE_5 = 0x70,
	/* Byte 6 of register 0x62 uses 0x70 to preserve the panel vendor setting.
	   The GC9A01A command descriptions omit this field, so keep the supplied bits. */
	PANEL_REGISTER_62_BYTE_6 = 0x70,
	/* Byte 7 of register 0x62 uses 0x18 to preserve the panel vendor setting.
	   The GC9A01A command descriptions omit this field, so keep the supplied bits. */
	PANEL_REGISTER_62_BYTE_7 = 0x18,
	/* Byte 8 of register 0x62 uses 0x0f to preserve the panel vendor setting.
	   The GC9A01A command descriptions omit this field, so keep the supplied bits. */
	PANEL_REGISTER_62_BYTE_8 = 0x0f,
	/* Byte 9 of register 0x62 uses 0x71 to preserve the panel vendor setting.
	   The GC9A01A command descriptions omit this field, so keep the supplied bits. */
	PANEL_REGISTER_62_BYTE_9 = 0x71,
	/* Byte 10 of register 0x62 uses 0xef to preserve the panel vendor setting.
	   The GC9A01A command descriptions omit this field, so keep the supplied bits. */
	PANEL_REGISTER_62_BYTE_10 = 0xef,
	/* Byte 11 of register 0x62 uses 0x70 to preserve the panel vendor setting.
	   The GC9A01A command descriptions omit this field, so keep the supplied bits. */
	PANEL_REGISTER_62_BYTE_11 = 0x70,
	/* Byte 12 of register 0x62 uses 0x70 to preserve the panel vendor setting.
	   The GC9A01A command descriptions omit this field, so keep the supplied bits. */
	PANEL_REGISTER_62_BYTE_12 = 0x70,
	/* Address 0x63 selects the vendor 63 register for the panel startup settings. */
	PANEL_REGISTER_63 = 0x63,
	/* The 0x63 command carries 12 payload bytes so the reader can locate the next command. */
	PANEL_REGISTER_63_BYTES = 12,
	/* Byte 1 of register 0x63 uses 0x18 to preserve the panel vendor setting.
	   The GC9A01A command descriptions omit this field, so keep the supplied bits. */
	PANEL_REGISTER_63_BYTE_1 = 0x18,
	/* Byte 2 of register 0x63 uses 0x11 to preserve the panel vendor setting.
	   The GC9A01A command descriptions omit this field, so keep the supplied bits. */
	PANEL_REGISTER_63_BYTE_2 = 0x11,
	/* Byte 3 of register 0x63 uses 0x71 to preserve the panel vendor setting.
	   The GC9A01A command descriptions omit this field, so keep the supplied bits. */
	PANEL_REGISTER_63_BYTE_3 = 0x71,
	/* Byte 4 of register 0x63 uses 0xf1 to preserve the panel vendor setting.
	   The GC9A01A command descriptions omit this field, so keep the supplied bits. */
	PANEL_REGISTER_63_BYTE_4 = 0xf1,
	/* Byte 5 of register 0x63 uses 0x70 to preserve the panel vendor setting.
	   The GC9A01A command descriptions omit this field, so keep the supplied bits. */
	PANEL_REGISTER_63_BYTE_5 = 0x70,
	/* Byte 6 of register 0x63 uses 0x70 to preserve the panel vendor setting.
	   The GC9A01A command descriptions omit this field, so keep the supplied bits. */
	PANEL_REGISTER_63_BYTE_6 = 0x70,
	/* Byte 7 of register 0x63 uses 0x18 to preserve the panel vendor setting.
	   The GC9A01A command descriptions omit this field, so keep the supplied bits. */
	PANEL_REGISTER_63_BYTE_7 = 0x18,
	/* Byte 8 of register 0x63 uses 0x13 to preserve the panel vendor setting.
	   The GC9A01A command descriptions omit this field, so keep the supplied bits. */
	PANEL_REGISTER_63_BYTE_8 = 0x13,
	/* Byte 9 of register 0x63 uses 0x71 to preserve the panel vendor setting.
	   The GC9A01A command descriptions omit this field, so keep the supplied bits. */
	PANEL_REGISTER_63_BYTE_9 = 0x71,
	/* Byte 10 of register 0x63 uses 0xf3 to preserve the panel vendor setting.
	   The GC9A01A command descriptions omit this field, so keep the supplied bits. */
	PANEL_REGISTER_63_BYTE_10 = 0xf3,
	/* Byte 11 of register 0x63 uses 0x70 to preserve the panel vendor setting.
	   The GC9A01A command descriptions omit this field, so keep the supplied bits. */
	PANEL_REGISTER_63_BYTE_11 = 0x70,
	/* Byte 12 of register 0x63 uses 0x70 to preserve the panel vendor setting.
	   The GC9A01A command descriptions omit this field, so keep the supplied bits. */
	PANEL_REGISTER_63_BYTE_12 = 0x70,
	/* Address 0x64 selects the vendor 64 register for the panel startup settings. */
	PANEL_REGISTER_64 = 0x64,
	/* The 0x64 command carries 7 payload bytes so the reader can locate the next command. */
	PANEL_REGISTER_64_BYTES = 7,
	/* Byte 1 of register 0x64 uses 0x28 to preserve the panel vendor setting.
	   The GC9A01A command descriptions omit this field, so keep the supplied bits. */
	PANEL_REGISTER_64_BYTE_1 = 0x28,
	/* Byte 2 of register 0x64 uses 0x29 to preserve the panel vendor setting.
	   The GC9A01A command descriptions omit this field, so keep the supplied bits. */
	PANEL_REGISTER_64_BYTE_2 = 0x29,
	/* Byte 3 of register 0x64 uses 0xf1 to preserve the panel vendor setting.
	   The GC9A01A command descriptions omit this field, so keep the supplied bits. */
	PANEL_REGISTER_64_BYTE_3 = 0xf1,
	/* Byte 4 of register 0x64 uses 1 to preserve the panel vendor setting.
	   The GC9A01A command descriptions omit this field, so keep the supplied bits. */
	PANEL_REGISTER_64_BYTE_4 = 1,
	/* Byte 5 of register 0x64 uses 0xf1 to preserve the panel vendor setting.
	   The GC9A01A command descriptions omit this field, so keep the supplied bits. */
	PANEL_REGISTER_64_BYTE_5 = 0xf1,
	/* Byte 6 of register 0x64 uses 0 to preserve the panel vendor setting.
	   The GC9A01A command descriptions omit this field, so keep the supplied bits. */
	PANEL_REGISTER_64_BYTE_6 = 0,
	/* Byte 7 of register 0x64 uses 7 to preserve the panel vendor setting.
	   The GC9A01A command descriptions omit this field, so keep the supplied bits. */
	PANEL_REGISTER_64_BYTE_7 = 7,
	/* Address 0x66 selects the vendor 66 register for the panel startup settings. */
	PANEL_REGISTER_66 = 0x66,
	/* The 0x66 command carries 10 payload bytes so the reader can locate the next command. */
	PANEL_REGISTER_66_BYTES = 10,
	/* Byte 1 of register 0x66 uses 0x3c to preserve the panel vendor setting.
	   The GC9A01A command descriptions omit this field, so keep the supplied bits. */
	PANEL_REGISTER_66_BYTE_1 = 0x3c,
	/* Byte 2 of register 0x66 uses 0 to preserve the panel vendor setting.
	   The GC9A01A command descriptions omit this field, so keep the supplied bits. */
	PANEL_REGISTER_66_BYTE_2 = 0,
	/* Byte 3 of register 0x66 uses 0xcd to preserve the panel vendor setting.
	   The GC9A01A command descriptions omit this field, so keep the supplied bits. */
	PANEL_REGISTER_66_BYTE_3 = 0xcd,
	/* Byte 4 of register 0x66 uses 0x67 to preserve the panel vendor setting.
	   The GC9A01A command descriptions omit this field, so keep the supplied bits. */
	PANEL_REGISTER_66_BYTE_4 = 0x67,
	/* Byte 5 of register 0x66 uses 0x45 to preserve the panel vendor setting.
	   The GC9A01A command descriptions omit this field, so keep the supplied bits. */
	PANEL_REGISTER_66_BYTE_5 = 0x45,
	/* Byte 6 of register 0x66 uses 0x45 to preserve the panel vendor setting.
	   The GC9A01A command descriptions omit this field, so keep the supplied bits. */
	PANEL_REGISTER_66_BYTE_6 = 0x45,
	/* Byte 7 of register 0x66 uses 0x10 to preserve the panel vendor setting.
	   The GC9A01A command descriptions omit this field, so keep the supplied bits. */
	PANEL_REGISTER_66_BYTE_7 = 0x10,
	/* Byte 8 of register 0x66 uses 0 to preserve the panel vendor setting.
	   The GC9A01A command descriptions omit this field, so keep the supplied bits. */
	PANEL_REGISTER_66_BYTE_8 = 0,
	/* Byte 9 of register 0x66 uses 0 to preserve the panel vendor setting.
	   The GC9A01A command descriptions omit this field, so keep the supplied bits. */
	PANEL_REGISTER_66_BYTE_9 = 0,
	/* Byte 10 of register 0x66 uses 0 to preserve the panel vendor setting.
	   The GC9A01A command descriptions omit this field, so keep the supplied bits. */
	PANEL_REGISTER_66_BYTE_10 = 0,
	/* Address 0x67 selects the vendor 67 register for the panel startup settings. */
	PANEL_REGISTER_67 = 0x67,
	/* The 0x67 command carries 10 payload bytes so the reader can locate the next command. */
	PANEL_REGISTER_67_BYTES = 10,
	/* Byte 1 of register 0x67 uses 0 to preserve the panel vendor setting.
	   The GC9A01A command descriptions omit this field, so keep the supplied bits. */
	PANEL_REGISTER_67_BYTE_1 = 0,
	/* Byte 2 of register 0x67 uses 0x3c to preserve the panel vendor setting.
	   The GC9A01A command descriptions omit this field, so keep the supplied bits. */
	PANEL_REGISTER_67_BYTE_2 = 0x3c,
	/* Byte 3 of register 0x67 uses 0 to preserve the panel vendor setting.
	   The GC9A01A command descriptions omit this field, so keep the supplied bits. */
	PANEL_REGISTER_67_BYTE_3 = 0,
	/* Byte 4 of register 0x67 uses 0 to preserve the panel vendor setting.
	   The GC9A01A command descriptions omit this field, so keep the supplied bits. */
	PANEL_REGISTER_67_BYTE_4 = 0,
	/* Byte 5 of register 0x67 uses 0 to preserve the panel vendor setting.
	   The GC9A01A command descriptions omit this field, so keep the supplied bits. */
	PANEL_REGISTER_67_BYTE_5 = 0,
	/* Byte 6 of register 0x67 uses 1 to preserve the panel vendor setting.
	   The GC9A01A command descriptions omit this field, so keep the supplied bits. */
	PANEL_REGISTER_67_BYTE_6 = 1,
	/* Byte 7 of register 0x67 uses 0x54 to preserve the panel vendor setting.
	   The GC9A01A command descriptions omit this field, so keep the supplied bits. */
	PANEL_REGISTER_67_BYTE_7 = 0x54,
	/* Byte 8 of register 0x67 uses 0x10 to preserve the panel vendor setting.
	   The GC9A01A command descriptions omit this field, so keep the supplied bits. */
	PANEL_REGISTER_67_BYTE_8 = 0x10,
	/* Byte 9 of register 0x67 uses 0x32 to preserve the panel vendor setting.
	   The GC9A01A command descriptions omit this field, so keep the supplied bits. */
	PANEL_REGISTER_67_BYTE_9 = 0x32,
	/* Byte 10 of register 0x67 uses 0x98 to preserve the panel vendor setting.
	   The GC9A01A command descriptions omit this field, so keep the supplied bits. */
	PANEL_REGISTER_67_BYTE_10 = 0x98,
	/* Address 0x74 selects the vendor 74 register for the panel startup settings. */
	PANEL_REGISTER_74 = 0x74,
	/* The 0x74 command carries 7 payload bytes so the reader can locate the next command. */
	PANEL_REGISTER_74_BYTES = 7,
	/* Byte 1 of register 0x74 uses 0x10 to preserve the panel vendor setting.
	   The GC9A01A command descriptions omit this field, so keep the supplied bits. */
	PANEL_REGISTER_74_BYTE_1 = 0x10,
	/* Byte 2 of register 0x74 uses 0x85 to preserve the panel vendor setting.
	   The GC9A01A command descriptions omit this field, so keep the supplied bits. */
	PANEL_REGISTER_74_BYTE_2 = 0x85,
	/* Byte 3 of register 0x74 uses 0x80 to preserve the panel vendor setting.
	   The GC9A01A command descriptions omit this field, so keep the supplied bits. */
	PANEL_REGISTER_74_BYTE_3 = 0x80,
	/* Byte 4 of register 0x74 uses 0 to preserve the panel vendor setting.
	   The GC9A01A command descriptions omit this field, so keep the supplied bits. */
	PANEL_REGISTER_74_BYTE_4 = 0,
	/* Byte 5 of register 0x74 uses 0 to preserve the panel vendor setting.
	   The GC9A01A command descriptions omit this field, so keep the supplied bits. */
	PANEL_REGISTER_74_BYTE_5 = 0,
	/* Byte 6 of register 0x74 uses 0x4e to preserve the panel vendor setting.
	   The GC9A01A command descriptions omit this field, so keep the supplied bits. */
	PANEL_REGISTER_74_BYTE_6 = 0x4e,
	/* Byte 7 of register 0x74 uses 0 to preserve the panel vendor setting.
	   The GC9A01A command descriptions omit this field, so keep the supplied bits. */
	PANEL_REGISTER_74_BYTE_7 = 0,
	/* Address 0x98 selects the vendor 98 register for the panel startup settings. */
	PANEL_REGISTER_98 = 0x98,
	/* The 0x98 command carries 2 payload bytes so the reader can locate the next command. */
	PANEL_REGISTER_98_BYTES = 2,
	/* Byte 1 of register 0x98 uses 0x3e to preserve the panel vendor setting.
	   The GC9A01A command descriptions omit this field, so keep the supplied bits. */
	PANEL_REGISTER_98_BYTE_1 = 0x3e,
	/* Byte 2 of register 0x98 uses 7 to preserve the panel vendor setting.
	   The GC9A01A command descriptions omit this field, so keep the supplied bits. */
	PANEL_REGISTER_98_BYTE_2 = 7,
	/* Enable display inversion to match the panel drive configuration. */
	INVERSION_ON = 0x21,
	/* The 0x21 command carries 0 payload bytes so the reader can locate the next command. */
	INVERSION_ON_BYTES = 0,
	/* Exit sleep so the supply voltages can stabilize before scanning. */
	SLEEP_OUT = 0x11,
	/* The 0x11 command carries 0 payload bytes so the reader can locate the next command. */
	SLEEP_OUT_BYTES = 0,
	/* Start display scanning after sleep exit so the panel shows stored pixels. */
	DISPLAY_ON = 0x29,
	/* Display on takes zero data bytes because the command alone starts scanning. */
	DISPLAY_ON_BYTES = 0,
};
