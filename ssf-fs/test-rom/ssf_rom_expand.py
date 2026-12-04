#!/usr/bin/env python3
# Expands a small Mega Drive ROM to a big test ROM for the Extended-SSF mapper.
# Bank 0 holds the source ROM, every other bank holds only a 16-bit big-endian
# label with its own bank number at the very beginning of the bank.
#
# usage: ssf_rom_expand.py src.bin [dst.bin] [-s size_in_mbytes]

import argparse
import os
import struct
import sys

BANK_SIZE = 0x80000	# 512 KiB
FILL_BYTE = 0xFF	# value for the unused space


def main():

	parser = argparse.ArgumentParser(description="Expand small ROM to a big SSF test ROM")
	parser.add_argument("src", help="source ROM file")
	parser.add_argument("dst", nargs="?", help="output ROM file (default: <src>_<size>m.<ext>)")
	parser.add_argument("-s", "--size", type=int, default=128, help="output size in MiB (default: 128)")
	args = parser.parse_args()

	bank_num = args.size * 0x100000 // BANK_SIZE

	if bank_num < 2 or bank_num > 0x10000:
		sys.exit("error: size is out of range")

	with open(args.src, "rb") as f:
		rom = f.read()

	if len(rom) == 0:
		sys.exit("error: source ROM is empty")

	if len(rom) > BANK_SIZE:
		sys.exit("error: source ROM is %d bytes, it does not fit in bank 0 (%d bytes)" % (len(rom), BANK_SIZE))

	dst = args.dst
	if dst is None:
		name, ext = os.path.splitext(args.src)
		dst = "%s_%dm%s" % (name, args.size, ext)

	if os.path.abspath(dst) == os.path.abspath(args.src):
		sys.exit("error: output file is the same as the source file")

	fill = bytes([FILL_BYTE])

	with open(dst, "wb") as f:

		# bank 0: source ROM padded to the bank size
		f.write(rom)
		f.write(fill * (BANK_SIZE - len(rom)))

		# all other banks: 16-bit bank number (m68000 byte order), then filler
		pad = fill * (BANK_SIZE - 2)
		for bank in range(1, bank_num):
			f.write(struct.pack(">H", bank))
			f.write(pad)

	print("%s: %d banks, %d bytes" % (dst, bank_num, bank_num * BANK_SIZE))


if __name__ == "__main__":
	main()
