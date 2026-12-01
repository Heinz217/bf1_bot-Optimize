"""IDA MCP: original instruction boundaries, installed bytes and continuation routes."""
import sys, json, re, struct, subprocess, tempfile
from pathlib import Path
import idapro
from ida_pro_mcp.idalib_server import idb_open
import ida_bytes as ib
import ida_ua as ua
import ida_lines
import idc

W = Path(__file__).resolve().parents[2]
HERE = Path(__file__).resolve().parent
B = 0x180000000
original = sys.argv[1] == 'original'
pe = W/'bin'/('dinput8_code.pe' if original else 'v3_2_code.pe')
print(idb_open(str(pe),build_caches=False)['message'])
old = json.loads((HERE.parent/'v3.1/all.json').read_text('utf8'))['patches']
rows = json.loads((HERE/'all.json').read_text('utf8'))['patches']
assert rows[:79] == old
with tempfile.TemporaryDirectory() as t:
    obj=Path(t)/'v32.o'
    subprocess.run(['as','-o',obj,HERE/'v32.s'],check=True)
    syms=subprocess.check_output(['nm','-n',obj],text=True)
s={n:int(a,16)+0xe0000 for a,n in re.findall(r'^([0-9a-f]+) t (\w+)$',syms,re.M)}

def read(a,n):
    return ib.get_bytes(B+a,n)

def ins(a):
    v=ua.insn_t()
    assert ua.decode_insn(v,B+a),hex(a)
    return v

def listing(v):
    if not ib.is_code(ib.get_full_flags(v.ea)) or ib.get_item_head(v.ea)!=v.ea:
        ib.del_items(v.ea,ib.DELIT_SIMPLE,v.size)
        ua.create_insn(v.ea)
    assert ib.is_code(ib.get_full_flags(v.ea)) and ib.get_item_head(v.ea)==v.ea,hex(v.ea)
    return ida_lines.tag_remove(idc.generate_disasm_line(v.ea,0))

def walk(a,b):
    pos=a
    while pos<b:
        v=ins(pos)
        print(f'{pos:06X} {read(pos,v.size).hex(" "):<26} {listing(v)}')
        yield v
        pos+=v.size
    assert pos==b,(hex(a),hex(pos),hex(b))

code=[row for row in rows[79:] if int(row['rva'],16)<0x22725c]
for row in (code if original else rows):
    a=int(row['rva'],16)
    payload=bytes.fromhex(row['expect' if original else 'bytes'])
    assert read(a,len(payload))==payload,hex(a)
for row in code:
    a=int(row['rva'],16)
    end=a+len(bytes.fromhex(row['bytes']))
    print(f'site {a:06X}–{end-1:06X} ({end-a}B) → {end:06X} next {listing(ins(end))}')
    list(walk(a,end))
    assert ins(end).size
if original:
    # Anchor the original ranges by following the actual native instruction stream.
    for start,end,sites in (
        (0xe4b30,0xe4c9e,(0xe4b8e,0xe4b95,0xe4bde,0xe4be4,0xe4c23,0xe4c29,0xe4c61)),
        (0xe8a9c,0xe8b4f,(0xe8b16,0xe8b22,0xe8b34,0xe8b3a,0xe8b44,0xe8b48)),
        (0xe9480,0xe94a4,(0xe9492,0xe9496)),
        (0xf51bf,0xf51d7,(0xf51c2,0xf51c7,0xf51d2)),
        (0x13dd30,0x13dd53,(0x13dd3c,0x13dd44,0x13dd47,0x13dd4f)),
    ):
        bounds=set()
        while start<end:
            bounds.add(start)
            start+=ins(start).size
        assert start==end and all(x in bounds for x in sites)
    print(f'IDA original: {len(code)} whole instruction spans and continuation boundaries')
else:
    decoded=list(walk(s["front"],s["front_end"]))+list(walk(s["sample"],s["recovery_end"]))
    starts={x.ea for x in decoded}
    near={x.ops[0].addr-B for x in decoded if x.ops[0].type==ua.o_near}
    required={0xe4b95,0xe4ba7,0xe4be4,0xe4c29,0xe4c61,0xe4c9e,0xe8b22,0xe8b3a,0xe8b44,0x40c50,0x40dd0,0x40e50,0xc57e0}
    assert {a for a in near if a<0x22725c}==required
    for a in near:
        assert B+a in starts or a in required
    hooks={0xe4b8e:'assignment',0xe4bde:'index_check',0xe4c23:'objective',0xe8b16:'sample',0xe8b34:'progress'}
    assert all(ins(a).ops[0].addr==B+s[n] for a,n in hooks.items())
    assert s["angles"]%16==0
    values=struct.unpack('<11f',read(s["angles"],44))
    expected=(1.5707963,-1.5707963,2.3561945,-2.3561945,.78539816,-.78539816,3.1415927,0,.65,.25,1.8)
    assert all(abs(a-b)<1e-6 for a,b in zip(values,expected))
    for a,v in ((0xe8b48,s['total_seconds']),(0x13dd3c,s['angles']),(0x13dd47,s['angles']+16)):
        i=ins(a)
        assert i.ops[1].addr==B+v
    for i in decoded:
        m=ua.print_insn_mnem(i.ea)
        assert m not in ('push','pop','ret','enter','leave')
        assert not (m in ('mov','lea','add','sub','and') and idc.print_operand(i.ea,0)=='rsp')
        if m=='call':
            assert i.ops[0].addr-B in {0x40c50,0x40dd0,0x40e50,0xc57e0}
    stock=(W/'bin/v3_1_image.bin').open('rb').read(0x305000)
    for a,b in ((0x227300,0x2274b6),(0x2274c0,0x22778e),(0x227800,0x227900),(0x227900,0x227be3),
                (0xf4a90,0xf51c2),(0xf51c7,0xf6430),(0x13dc3a,0x13dd3c),(0xe91da,0xe9492)):
        assert read(a,b-a)==stock[a:b],hex(a)
    print(f'IDA patched: {len(rows)} byte rows; {len(hooks)} hooks; {len(decoded)} cave instructions; floats, reserved ranges and destinations OK')
idapro.close_database(False)

