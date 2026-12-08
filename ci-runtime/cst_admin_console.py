"""Local-only CST administrator console. Does not JOIN or consume a player slot."""
import argparse
import getpass
import re
import socket

def main():
    parser=argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--port",type=int,default=27040)
    parser.add_argument("--name",default="Host")
    args=parser.parse_args()
    if not 1<=args.port<=65535 or not re.fullmatch(r"[A-Za-z0-9_-]{1,48}",args.name):
        parser.error("Invalid local port or account name")
    token=getpass.getpass("Administrator access token: ")
    if not re.fullmatch(r"[0-9a-f]{64}",token):
        parser.error("Expected the generated access token")
    with socket.create_connection(("127.0.0.1",args.port),timeout=5) as sock,sock.makefile("rwb") as stream:
        def send(command):
            stream.write((command+"\n").encode("ascii"));stream.flush()
            raw=stream.readline(16384)
            if not raw.endswith(b"\n"):raise RuntimeError("Server closed connection or reply too large")
            return raw.decode("ascii").strip()
        reply=send("AUTH "+args.name+" "+token)
        del token
        if reply!="OK AUTH" or send("ADMIN ROLE")!="ADMINROLE admin":
            raise RuntimeError("Administrator access denied")
        print("Connected (local administration, no game slot).")
        print("Commands: events, kick NAME, block NAME, unblock NAME, quit")
        while True:
            try:parts=input("CST admin> ").strip().split()
            except (EOFError,KeyboardInterrupt):break
            if not parts:continue
            command=parts[0].lower()
            if command=="quit" and len(parts)==1:break
            if command=="events" and len(parts)==1:
                result=send("ADMIN EVENTS")
                print(result.replace(" | ","\n"));continue
            if command in ("kick","block","unblock") and len(parts)==2 and re.fullmatch(r"[A-Za-z0-9_-]{1,48}",parts[1]):
                print(send("ADMIN "+command.upper()+" "+parts[1]));continue
            print("Unknown command. Use events, kick NAME, block NAME, unblock NAME, quit.")

if __name__=="__main__":
    try:main()
    except (OSError,RuntimeError) as error:raise SystemExit(str(error))
