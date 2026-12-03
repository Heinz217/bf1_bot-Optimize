
import sys, struct, os, re
dump = sys.argv[1]
base = int(sys.argv[2], 16) if len(sys.argv) > 2 else 0
d = open(dump,'rb').read()
print("dump %s  size=%.1f MB base=%#x" % (os.path.basename(dump), len(d)/1048576.0, base))

def find_all(needle):
    out=[]; i=0; n=len(d); m=len(needle)
    while True:
        i = d.find(needle, i)
        if i < 0: return out
        out.append(i); i += 1

print("--- config keys ---")
for k in ("InitialTickets","Battalion2Tickets","Battalion3Tickets","Battalion4Tickets",
          "SectorMinimumTickets","RetreatKillTickets","EA_email","EA_password","BayonetCharge","Operations"):
    a = find_all(k.encode('ascii'))
    u = find_all(k.encode('utf-16-le'))
    print("  %-24s ascii=%-3d utf16=%-3d %s" % (k, len(a), len(u),
          ("@" + ",".join(hex(base+x) for x in (a+u)[:6])) if (a or u) else ""))

print("--- ebx field hashes (djb2 xor) ---")
names = ["RespawnDelay","SpawnDelay","MinRespawnTime","InitialSpawnDelay","AltDeployTime","DeployTime",
         "NewSpawnDelay","SquadSpawnNewSpawnDelay","PostReviveShortRespawnTime","SoldierRespawnTimeScale",
         "VehicleRespawnTimeScale","DeployVerificationTimeout","InvalidDeployTimeOut","DeploySettings",
         "UseSpawnDelayForQuickSwitch","DisableZoomOnDeployTime","InitialTicketCount","TicketCountScale"]
def h33(name):
    h = 5381
    for ch in name:
        h = ((h * 33) & 0xFFFFFFFF) ^ ord(ch)
    return h
for n in names:
    hv = h33(n)
    hits = []
    for pat in (struct.pack('<I', hv), struct.pack('>I', hv)):
        hits += find_all(pat)
    hits = sorted(set(hits))
    if hits:
        print("  %-34s %#010x hits=%d %s" % (n, hv, len(hits), ",".join(hex(base+x) for x in hits[:8])))
    else:
        print("  %-34s %#010x hits=0" % (n, hv))
