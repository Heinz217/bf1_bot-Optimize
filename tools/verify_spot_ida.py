"""IDA MCP: original CALL boundaries, retained table, and emitted C relays."""
from pathlib import Path
import json,sys,struct
import idapro
from ida_pro_mcp.idalib_server import idb_open
import ida_bytes as b, ida_ua as u, ida_segment as s, idc, ida_lines

W=Path(__file__).resolve().parents[2]
HERE=Path(__file__).resolve().parent
B=0x180000000
SITES={0xb9c01:(0x66e60,'e8 5a d2 fa ff'),
       0x58dac:(0xc7390,'e8 df e5 06 00'),
       0x58e43:(0x80780,'e8 38 79 02 00')}
def ins(ea):
    i=u.insn_t()
    assert u.decode_insn(i,ea),hex(ea)
    return i
def display(i):
    if not b.is_code(b.get_full_flags(i.ea)) or b.get_item_head(i.ea)!=i.ea:
        b.del_items(i.ea,b.DELIT_SIMPLE,i.size)
        u.create_insn(i.ea)
    return ida_lines.tag_remove(idc.generate_disasm_line(i.ea,0))
mode=sys.argv[1]
print(idb_open(str(W/'bin'/('dinput8_code.pe' if mode=='stock' else 'v3_3_code.pe')),build_caches=False)['message'])
for address,(target,raw) in SITES.items():
    a=B+address
    i=ins(a); next_=ins(a+i.size)
    assert i.size==5 and i.ops[0].addr==B+target and b.get_bytes(a,5)==bytes.fromhex(raw)
    print(f'{address:06X}: {raw} | {display(i)} | {address+i.size:06X}: {display(next_)}')
if mode!='stock':
    rows=json.loads((HERE/'all.json').read_text('utf8'))['patches']
    prev=json.loads((HERE.parent/'v3.2/all.json').read_text('utf8'))['patches']
    assert rows==prev and len(rows)==97
    for row in rows:
        v=bytes.fromhex(row['bytes'])
        assert b.get_bytes(B+int(row['rva'],16),len(v))==v,row['rva']
    original=(W/'bin/v3_2_image.bin').open('rb').read(0x305000)
    assert b.get_bytes(B+0x227300,0x227e1c-0x227300)==original[0x227300:0x227e1c]
    relays=Path(sys.argv[2]).read_text('utf8').splitlines()
    anchor=0x182000000
    assert s.add_segm(0,anchor,anchor+0x300000,'TEST_RELAYS','CODE')
    assert s.set_segm_addressing(s.getseg(anchor),2)
    for k,line in enumerate(relays):
        words=line.split(); rva,at,tramp=map(lambda x:int(x,16),words[:3])
        src=anchor+k*0x100000
        dest=src+tramp-at
        machine=bytes.fromhex(' '.join(words[3:8]))
        relay=bytes.fromhex(' '.join(words[8:22]))
        b.put_bytes(src,machine)
        b.put_bytes(dest,relay)
        call,jump=ins(src),ins(dest)
        assert rva in SITES and call.size==5 and call.ops[0].addr==dest
        assert jump.size==6 and jump.ops[0].addr==dest+6 and relay[:6]==b'\xff\x25\0\0\0\0'
        print(f'{rva:06X} installed: {machine.hex(" ")} {display(call)} | relay {relay[:6].hex(" ")} {display(jump)}')
    assert len(relays)==len(SITES)
    print('IDA: 97 retained rows, 3 verified CALL relays, zero mod code-cave writes')
else:
    print('IDA: 3 whole original CALL instructions/return boundaries match')
idapro.close_database(False)

