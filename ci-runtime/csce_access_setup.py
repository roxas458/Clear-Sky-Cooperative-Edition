"""Create a NEW private server access policy with independent random tokens.
Keep the resulting file private. Never reuse account passwords.
"""
import argparse
from pathlib import Path
import re
import secrets

def main():
    p=argparse.ArgumentParser(description=__doc__)
    p.add_argument("--admin",required=True)
    p.add_argument("--player",action="append",default=[])
    p.add_argument("--directory",type=Path,default=Path.cwd())
    a=p.parse_args()
    names=[a.admin]+a.player
    if len(names)>256 or any(not re.fullmatch(r"[A-Za-z0-9_-]{1,48}",n) or n=="-" for n in names):
        p.error("Invalid names or too many accounts")
    if len(set(n.lower() for n in names))!=len(names):p.error("Duplicate account names")
    path=a.directory/"cst_access.local"
    with path.open("x",encoding="ascii") as f:
        f.write(f"CSTACCESS1 {len(names)}\n")
        for i,name in enumerate(names):
            f.write(f"{name} {'admin' if i==0 else 'player'} {secrets.token_hex(32)}\n")
    print("Created private policy:",path)
    print("Keep the file private; distribute only each participant's own token privately.")
    print("Restart the server to activate. Do not expose this unencrypted service publicly.")

if __name__=="__main__":main()
