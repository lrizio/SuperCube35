"""Build the built-in NXDN ID -> callsign table (tools/data/nxdnids.bin, embedded in the firmware by platformio.ini) from NXDN.csv
(RadioID.net list, https://www.pistar.uk/downloads/NXDN.csv: RADIO_ID,CALLSIGN,FIRST_NAME,...). Only the ID and callsign are kept.
Layout: sorted 10-byte records (u16 id LE, 8-byte callsign, NUL padded). Run:  python tools/build_nxdnids.py"""
import os, re, struct
os.chdir(os.path.join(os.path.dirname(os.path.abspath(__file__)), '..'))
recs, bad = {}, 0
for line in open('tools/data/NXDN.csv', encoding='utf-8', errors='replace'):
    p = line.strip().split(',')
    if len(p) < 2 or not p[0].isdigit(): continue
    cs = p[1].strip().upper()
    if 0 < int(p[0]) < 65536 and re.fullmatch('[A-Z0-9]{3,8}', cs): recs[int(p[0])] = cs
    else: bad += 1
with open('tools/data/nxdnids.bin', 'wb') as f:
    for i in sorted(recs): f.write(struct.pack('<H', i) + recs[i].encode().ljust(8, b'\0'))
print(len(recs), 'records,', bad, 'bad lines,', 10 * len(recs), 'bytes')
