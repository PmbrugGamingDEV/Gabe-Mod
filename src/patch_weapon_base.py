"""Add virtual weapon-script lookup to GabeMod's existing shared base. Back up first."""
from pathlib import Path
import sys, re
root=Path(sys.argv[1]) if len(sys.argv)==2 else Path('.')
shared=root/'game'/'shared' if (root/'game'/'shared').is_dir() else root/'src'/'game'/'shared'
h=shared/'basecombatweapon_shared.h'; c=shared/'basecombatweapon_shared.cpp'
changes=[]
for path,old,new in [(h,'virtual void\t\t\tPrecache(void);','virtual void\t\t\tPrecache(void);\n\tvirtual const char* GetWeaponScriptName() const { return GetClassname(); }'),(c,'ReadWeaponDataFromFileForSlot(filesystem, GetClassname(), &m_hWeaponFileInfo, GetEncryptionKey())','ReadWeaponDataFromFileForSlot(filesystem, GetWeaponScriptName(), &m_hWeaponFileInfo, GetEncryptionKey())')]:
    original=path.read_bytes(); old=old.encode(); new=new.encode(); newline=b'\r\n' if b'\r\n' in original else b'\n'; new=new.replace(b'\n',newline)
    if new in original or (path==h and b"virtual const char* GetWeaponScriptName() const" in original): continue
    if path==h and original.count(old)!=1:
        matches=re.findall(rb'virtual[ \t]+void[ \t]+Precache\(void\);',original)
        if len(matches)==1:
            old=matches[0]; new=old+newline+b'\tvirtual const char* GetWeaponScriptName() const { return GetClassname(); }'
    if original.count(old)!=1: raise SystemExit(f'Unexpected source in {path}; no changes written. See README for manual edit.')
    changes.append((path,original,original.replace(old,new,1)))
for path,original,updated in changes:
    backup=path.with_name(path.name+'.swep.bak')
    if not backup.exists(): backup.write_bytes(original)
    path.write_bytes(updated)
    print('Patched',path)
