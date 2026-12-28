"""JPEG receiver for StreamMii's documented UDP wire format.
Independent implementation; upstream: ItsFuntum/StreamMii receiver.py.
Only JPEG compression (3) is accepted; no conversion or external dependencies.
"""
import socket, struct, time, threading
HEADER = struct.Struct("!IIHHHHHIIHBBB")
MAGIC = 0x5354524D
VIDEO_PORT = 4242
MAX_BYTES = 4 * 1024 * 1024
class VideoReceiver:
    def __init__(self, source=lambda:""):
        self.source=source
        self.condition=threading.Condition()
        self.pending={}
        self.latest=None
        self.source_ip=""
        self.seq=0
        self.frame_id=None
        self.last=0.0
        self.error=""
    def start(self):
        try:
            self.sock=socket.socket(socket.AF_INET,socket.SOCK_DGRAM)
            self.sock.setsockopt(socket.SOL_SOCKET,socket.SO_RCVBUF,4*1024*1024)
            self.sock.bind(("0.0.0.0",VIDEO_PORT))
            self.sock.settimeout(.5)
        except OSError as e:
            self.error=f"Port vidéo {VIDEO_PORT} indisponible : {e}"
            return
        threading.Thread(target=self.run,daemon=True).start()
    def run(self):
        while True:
            try: packet,addr=self.sock.recvfrom(65535)
            except TimeoutError:
                self.prune(time.monotonic()); continue
            except OSError: return
            self.ingest(packet,addr[0])
    def prune(self,now):
        for k,entry in list(self.pending.items()):
            if now-entry[0]>1: self.pending.pop(k,None)
        while len(self.pending)>8:
            self.pending.pop(next(iter(self.pending)))
    def ingest(self,packet,ip):
        source=self.source()
        if source and source!=ip: return
        # Require a selected console on the LAN.
        if not source: return
        if len(packet)<HEADER.size: return
        magic,frame,index,count,w,h,pitch,csize,osize,psize,compression,keyframe,srgb=HEADER.unpack_from(packet)
        if magic!=MAGIC: return
        if compression!=3:
            with self.condition: self.error="Le plugin doit transmettre la vidéo en JPEG."
            return
        if not (1<=count<=8192 and index<count and 1<=w<=1920 and 1<=h<=1080 and 1<=csize<=MAX_BYTES and 1<=psize<=len(packet)-HEADER.size): return
        now=time.monotonic()
        self.prune(now)
        key=(ip,frame)
        entry=self.pending.get(key)
        if entry is None:
            entry=(now,count,csize,{})
            self.pending[key]=entry
        if entry[1:3]!=(count,csize):
            self.pending.pop(key,None);return
        parts=entry[3]
        parts[index]=packet[HEADER.size:HEADER.size+psize]
        if sum(map(len,parts.values()))>csize:
            self.pending.pop(key,None);return
        if len(parts)!=count: return
        self.pending.pop(key,None)
        raw=b"".join(parts[i] for i in range(count))
        if len(raw)!=csize or not raw.startswith(b"\xff\xd8") or not raw.endswith(b"\xff\xd9"): return
        with self.condition:
            if ip==self.source_ip and now-self.last<2 and self.frame_id is not None:
                # Reject reordered/duplicate older frames, accounting for uint32 wrap.
                diff=(frame-self.frame_id)&0xffffffff
                if diff==0 or diff>=0x80000000:return
            self.latest=raw
            self.last=now
            self.source_ip=ip
            self.frame_id=frame
            self.seq+=1
            self.error=""
            self.condition.notify_all()
    def status(self):
        with self.condition:
            active=bool(self.latest and self.source_ip==self.source() and time.monotonic()-self.last<2)
            return {"video":active,"video_message":"Vidéo connectée" if active else self.error or "En attente du plugin HN"}
    def wait(self,seq,timeout=1):
        with self.condition:
            self.condition.wait_for(lambda:self.seq!=seq,timeout)
            if self.seq==seq or self.source_ip!=self.source() or time.monotonic()-self.last>=2: return self.seq,None
            return self.seq,self.latest
