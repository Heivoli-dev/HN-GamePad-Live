"""HN GamePad Live — local TCP-to-HTTP bridge, Python 3 standard library."""
import argparse, json, socket, threading, time, webbrowser
from http.server import BaseHTTPRequestHandler, ThreadingHTTPServer
from pathlib import Path
from urllib.parse import urlparse
from streammii import VideoReceiver
ROOT = Path(__file__).resolve().parent
PORT = 56709
NEUTRAL = {"axes":[0]*4,"buttons":[{"pressed":False,"value":0} for _ in range(16)],"connected":False}
def read_frame(stream):
    prefix = b""
    while True:
        char = stream.read(1)
        if char == b"#": break
        if not char or not char.isdigit() or len(prefix)>=6: raise ValueError("Invalid NIS frame")
        prefix += char
    size = int(prefix)
    if not 0 < size <= 65536: raise ValueError("Invalid frame size")
    data = stream.read(size)
    if len(data)!=size: raise EOFError("Incomplete NIS frame")
    obj=json.loads(data)
    if not isinstance(obj.get("axes"),list) or not isinstance(obj.get("buttons"),list): raise ValueError("Invalid controller data")
    return obj
class Bridge:
    def __init__(self, host):
        self.host=host
        self.lock=threading.Lock()
        self.state=dict(NEUTRAL)
        self.message="En attente de connexion"
        self.generation=0
        self.sock=None
        if host: self.connect(host)
    def connect(self, host):
        with self.lock:
            self.generation+=1
            g=self.generation
            self.host=host
            self.state=dict(NEUTRAL)
            self.message="Connexion…"
            if self.sock:
                try: self.sock.shutdown(socket.SHUT_RDWR)
                except OSError: pass
        threading.Thread(target=self.worker,args=(host,g),daemon=True).start()
    def worker(self,host,g):
        while self.generation==g:
            try:
                with socket.create_connection((host,PORT),timeout=2) as s:
                    with self.lock:
                        if self.generation!=g: return
                        self.sock=s
                    with s.makefile("rb") as stream:
                        while self.generation==g:
                            start=time.monotonic()
                            s.sendall(b"1#0") # NIS reads a request before returning a length-prefixed JSON frame
                            state=read_frame(stream)
                            state["connected"]=True
                            with self.lock:
                                if self.generation!=g: return
                                self.state=state
                                self.message="Connecté"
                            time.sleep(max(0,1/60-(time.monotonic()-start)))
            except (OSError,ValueError,EOFError,TypeError) as e:
                with self.lock:
                    if self.generation!=g: return
                    self.state=dict(NEUTRAL)
                    self.message="Wii U indisponible — nouvelle tentative"
                time.sleep(1)
    def snapshot(self):
        with self.lock: return {**self.state,"message":self.message,"host":self.host or ""}
def main():
    parser=argparse.ArgumentParser()
    parser.add_argument("--ip",default="")
    parser.add_argument("--port",default=8765,type=int)
    args=parser.parse_args()
    bridge=Bridge(args.ip)
    video=VideoReceiver(lambda: bridge.host)
    video.start()
    def pc_ip():
        if not bridge.host: return ""
        try:
            with socket.socket(socket.AF_INET,socket.SOCK_DGRAM) as probe:
                probe.connect((bridge.host,4242))
                return probe.getsockname()[0]
        except OSError: return ""
    class Handler(BaseHTTPRequestHandler):
        def send_bytes(self,data,content_type,status=200):
            self.send_response(status);self.send_header("Content-Type",content_type);self.send_header("Cache-Control","no-store");self.send_header("Content-Length",str(len(data)));self.end_headers();self.wfile.write(data)
        def do_GET(self):
            path=urlparse(self.path).path
            if path=="/state": self.send_bytes(json.dumps({**bridge.snapshot(),**video.status(),"pc_ip":pc_ip()}).encode(),"application/json")
            elif path=="/video.mjpg":
                self.send_response(200)
                self.send_header("Content-Type","multipart/x-mixed-replace; boundary=hnframe")
                self.send_header("Cache-Control","no-store")
                self.end_headers()
                seq=-1
                try:
                    while True:
                        seq,frame=video.wait(seq)
                        if frame:
                            self.wfile.write(b"--hnframe\r\nContent-Type: image/jpeg\r\nContent-Length: "+str(len(frame)).encode()+b"\r\n\r\n"+frame+b"\r\n")
                            self.wfile.flush()
                except (OSError,ConnectionError): pass
            elif path in ("/","/index.html"): self.send_bytes((ROOT/"index.html").read_bytes(),"text/html; charset=utf-8")
            elif path=="/shell.png" and (ROOT/"shell.png").exists(): self.send_bytes((ROOT/"shell.png").read_bytes(),"image/png")
            else: self.send_error(404)
        def do_POST(self):
            if self.path!="/connect" or self.headers.get("Origin") not in (None,f"http://127.0.0.1:{args.port}",f"http://localhost:{args.port}"):
                self.send_error(403);return
            try:
                import ipaddress
                size=int(self.headers.get("Content-Length",0))
                if not 0<size<=1024: raise ValueError()
                host=str(ipaddress.IPv4Address(json.loads(self.rfile.read(size))["host"]))
                bridge.connect(host)
                self.send_bytes(b'{"ok":true}',"application/json")
            except (ValueError,KeyError,TypeError): self.send_error(400,"Adresse IPv4 invalide")
        def log_message(self,*args): pass
    server=ThreadingHTTPServer(("127.0.0.1",args.port),Handler)
    url=f"http://127.0.0.1:{args.port}/"
    print("HN GamePad Live : "+url+" — Ctrl+C pour arrêter",flush=True)
    webbrowser.open(url)
    try: server.serve_forever()
    except KeyboardInterrupt: pass
    finally: server.server_close()
if __name__=="__main__": main()
