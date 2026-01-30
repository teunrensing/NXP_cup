import socket
import threading

class TcpClient:
    def __init__(self, host, port, log_callback, recv_callback):
        self.host = host
        self.port = port
        self.log_callback = log_callback
        self.recv_callback = recv_callback
        self.sock = None
        self.running = False

    def connect(self):
        self.sock = socket.socket(socket.AF_INET, socket.SOCK_STREAM)
        try:
            self.sock.connect((self.host, self.port))
            self.running = True
            self.log_callback(f"[INFO] Connected to {self.host}:{self.port}")
            threading.Thread(target=self.receive_loop, daemon=True).start()
        except Exception as e:
            self.log_callback(f"[ERROR] Cannot connect: {e}")

    def send(self, msg):
        try:
            self.sock.sendall(msg.encode("utf-8"))
        except Exception as e:
            self.log_callback(f"[ERROR] Send failed: {e}")

    def receive_loop(self):
        while self.running:
            try:
                data = self.sock.recv(4096)
                if not data:
                    self.log_callback("[INFO] Connection closed by server")
                    self.running = False
                    break
                
                decoded = data.decode("utf-8").strip()
                self.recv_callback(decoded)
            except Exception as e:
                self.log_callback(f"[ERROR] Receive failed: {e}")
                self.running = False
                break

    def stop(self):
        self.running = False
        if self.sock:
            try: self.sock.close()
            except: pass