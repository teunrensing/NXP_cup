import tkinter as tk
from tkinter import ttk, scrolledtext, messagebox
import time
import os
import csv
import platform
import numpy as np
from datetime import datetime
import matplotlib.pyplot as plt
from matplotlib.backends.backend_tkagg import FigureCanvasTkAgg

# --- VLC CONFIGURATION ---
if platform.system() == "Windows":
    vlc_paths = [r"C:\Program Files\VideoLAN\VLC", r"C:\Program Files (x86)\VideoLAN\VLC"]
    for p in vlc_paths:
        if os.path.exists(p):
            os.add_dll_directory(p)
            break
try:
    import vlc
except ImportError:
    pass 

from config import *
from network import TcpClient
from visualizations import TrackMap
from analysis import LapAnalyzer

class App:
    def __init__(self, root, ip, port):
        self.root = root
        root.title("Racing Control Dashboard")
        root.geometry("900x700") # Main window size
        self.mode_map = {"Red": "0", "Blue": "1", "Green": "2"}
        
        # ================= LAYOUT =================
        # 1. Left (Settings)
        self.left_frame = tk.Frame(root, padx=10, pady=10, width=280)
        self.left_frame.pack(side=tk.LEFT, fill=tk.Y, expand=False)
        self.left_frame.pack_propagate(False)
        
        # 2. Right (Video + Stats)
        self.right_frame = tk.Frame(root, bg="#222", padx=10, pady=10)
        self.right_frame.pack(side=tk.RIGHT, fill=tk.BOTH, expand=True)

        self.setup_left_panel(ip, port)
        self.setup_right_panel()

        # ================= STATE =================
        self.vlc_instance = None; self.player = None
        
        # Window Management (The Grid Slots)
        # We track which window occupies which slot
        self.window_slots = [None, None] # [Slot 0 (Top), Slot 1 (Bottom)]
        self.graph_window = None
        self.track_map_obj = None

        # Data Arrays
        self.graph_time_data = []
        self.graph_center_data = []
        self.graph_area_data = []
        self.graph_speed_data = []
        
        self.current_lap = 0
        self.last_lap_start_time = time.time()
        self.last_detected_time = 0
        self.on_line_previously = False
        
        save_config(ip, port)
        self.client = TcpClient(ip, port, self.log_message, self.parse_received)
        
        # Start loops
        self.animate_graph()
        self.animate_map()

    # ================= WINDOW SNAPPING LOGIC =================
    def snap_window(self, new_window, width=500, height=350):
        """
        Snaps a popup window to the right of the main window.
        Fills the first available vertical slot.
        """
        self.root.update_idletasks() # Ensure geometry is current
        
        # 1. Get Main Window Coordinates
        mx = self.root.winfo_rootx()
        my = self.root.winfo_rooty()
        mw = self.root.winfo_width()
        
        # 2. Find first empty slot
        slot_index = 0
        if self.window_slots[0] and self.window_slots[0].winfo_exists():
            slot_index = 1 # Top slot taken, try bottom
        
        # 3. Calculate Position
        pad = 10
        target_x = mx + mw + pad
        target_y = my + (slot_index * (height + pad))
        
        # 4. Apply Geometry
        new_window.geometry(f"{width}x{height}+{target_x}+{target_y}")
        
        # 5. Register Slot
        self.window_slots[slot_index] = new_window
        
        # 6. Bind closing event to clear slot
        def on_close():
            self.window_slots[slot_index] = None
            new_window.destroy()
        new_window.protocol("WM_DELETE_WINDOW", on_close)

    def open_graph_window(self):
        if self.graph_window is None or not self.graph_window.winfo_exists():
            self.graph_window = tk.Toplevel(self.root)
            self.graph_window.title("Live Telemetry")
            
            # 1. Create 3 Rows (3, 1)
            # 2. Increase height to (6, 9) so it isn't squashed
            self.fig_graph, (self.ax1, self.ax2, self.ax3) = plt.subplots(3, 1, sharex=True, figsize=(6, 9))
            
            # Adjust spacing so titles don't overlap
            self.fig_graph.tight_layout(pad=3.0)
            
            self.canvas_graph = FigureCanvasTkAgg(self.fig_graph, master=self.graph_window)
            self.canvas_graph.get_tk_widget().pack(fill=tk.BOTH, expand=True)
            
            self.snap_window(self.graph_window)
        else:
            self.graph_window.lift()

    def open_track_map(self):
        if self.track_map_obj is None or not self.track_map_obj.window.winfo_exists():
            # Create the object (which creates the window internally)
            self.track_map_obj = TrackMap(self.root)
            
            # SNAP IT!
            self.snap_window(self.track_map_obj.window)
        else:
            self.track_map_obj.window.lift()

    # ================= GUI SETUP HELPERS =================
    def setup_left_panel(self, ip, port):
        # Connection
        conn_frame = tk.LabelFrame(self.left_frame, text="Connection")
        conn_frame.pack(fill="x", pady=5)
        self.ip_entry = ttk.Entry(conn_frame, width=15); self.ip_entry.insert(0, ip); self.ip_entry.pack(side=tk.LEFT, padx=2)
        self.port_entry = ttk.Entry(conn_frame, width=6); self.port_entry.insert(0, port); self.port_entry.pack(side=tk.LEFT, padx=2)
        self.connect_btn = ttk.Button(conn_frame, text="Connect", command=self.connect); self.connect_btn.pack(side=tk.LEFT, padx=2)
        self.disconnect_btn = ttk.Button(conn_frame, text="Disc", command=self.disconnect); self.disconnect_btn.pack(side=tk.LEFT, padx=2)

        # Log & Video
        log_frame = tk.LabelFrame(self.left_frame, text="Logging")
        log_frame.pack(fill="x", pady=5)
        self.csv_name_entry = ttk.Entry(log_frame); self.csv_name_entry.insert(0, "telemetry.csv"); self.csv_name_entry.pack(fill="x")
        self.log_to_csv = tk.BooleanVar(value=True)
        ttk.Checkbutton(log_frame, text="CSV Log", variable=self.log_to_csv).pack(anchor="w")
        self.record_video = tk.BooleanVar(value=False)
        ttk.Checkbutton(log_frame, text="Record Video", variable=self.record_video).pack(anchor="w")
        ttk.Button(log_frame, text="Clear CSV", command=self.clear_csv).pack(fill="x")

        # Tuning
        tune_frame = tk.LabelFrame(self.left_frame, text="Tuning")
        tune_frame.pack(fill="both", expand=True, pady=5)
        self.entries = {}
        self.mode_combo = ttk.Combobox(tune_frame, values=["Red", "Blue", "Green"], state="readonly")
        self.mode_combo.current(0); self.mode_combo.pack(fill="x")
        
        fields = ["steeringgamma", "speedgamma", "min_speed", "max_speed", "P", "I", "D", 
                  "brake_weight", "aim_weight_near", "aim_weight_far"]
        for f in fields:
            fr = tk.Frame(tune_frame); fr.pack(fill="x")
            tk.Label(fr, text=f).pack(side=tk.LEFT)
            e = ttk.Entry(fr, width=8); e.pack(side=tk.RIGHT); self.entries[f] = e

        last = load_last_values()
        for k, e in self.entries.items():
            if k in last: e.delete(0, tk.END); e.insert(0, last[k])

        ttk.Button(self.left_frame, text="SEND ALL", command=self.send_values).pack(fill="x", pady=10)
        self.log = scrolledtext.ScrolledText(self.left_frame, height=8); self.log.pack(fill="x")

    def setup_right_panel(self):
        # 1. Video (Top)
        self.video_container = tk.Frame(self.right_frame, bg="black", height=450)
        self.video_container.pack(side=tk.TOP, fill=tk.X, pady=(0, 10))
        self.video_container.pack_propagate(False)
        self.video_panel = tk.Label(self.video_container, bg="black", text="Waiting for Stream...", fg="white")
        self.video_panel.pack(fill=tk.BOTH, expand=True)
        
        # 2. Controls Row
        ctrl = tk.Frame(self.right_frame, bg="#222")
        ctrl.pack(fill=tk.X, pady=5)
        btn_style = {"bg": "#444", "fg": "white", "relief": "flat", "width": 15}
        tk.Button(ctrl, text="Open Live Graph", command=self.open_graph_window, **btn_style).pack(side=tk.LEFT, padx=5)
        tk.Button(ctrl, text="Open Track Map", command=self.open_track_map, **btn_style).pack(side=tk.LEFT, padx=5)
        tk.Button(ctrl, text="Analyze Data", command=self.run_analysis,**btn_style).pack(side=tk.LEFT, padx=5)
        
        # 3. Big Dashboard Numbers (Bottom)
        dash = tk.Frame(self.right_frame, bg="#222")
        dash.pack(fill=tk.BOTH, expand=True)
        
        # Speed
        f1 = tk.Frame(dash, bg="black", bd=2); f1.pack(side=tk.LEFT, fill=tk.BOTH, expand=True, padx=5)
        tk.Label(f1, text="SPEED", fg="gray", bg="black").pack(pady=5)
        self.lbl_speed = tk.Label(f1, text="0", font=("Impact", 60), fg="cyan", bg="black"); self.lbl_speed.pack()
        
        # Lap
        f2 = tk.Frame(dash, bg="black", bd=2); f2.pack(side=tk.LEFT, fill=tk.BOTH, expand=True, padx=5)
        tk.Label(f2, text="LAP", fg="gray", bg="black").pack(pady=5)
        self.lbl_lap = tk.Label(f2, text="0", font=("Arial", 60, "bold"), fg="lime", bg="black"); self.lbl_lap.pack()
        
        # Time
        f3 = tk.Frame(dash, bg="black", bd=2); f3.pack(side=tk.LEFT, fill=tk.BOTH, expand=True, padx=5)
        tk.Label(f3, text="TIME", fg="gray", bg="black").pack(pady=5)
        self.lbl_time = tk.Label(f3, text="0.00s", font=("Arial", 40), fg="white", bg="black"); self.lbl_time.pack()

    # ================= LOGIC & ANIMATION =================
    def connect(self):
        self.client.host = self.ip_entry.get(); self.client.port = int(self.port_entry.get())
        save_config(self.client.host, self.client.port)
        self.client.connect(); self.start_video()

    def disconnect(self):
        self.client.disconnect(); self.stop_video()

    def start_video(self):
        if self.player and self.player.is_playing(): return
        
        # --- STABLE LOW LATENCY ---
        self.vlc_instance = vlc.Instance(
            "--no-xlib",
            "--network-caching=100",      # 0ms buffer (Keep this!)
            "--live-caching=100",
            "--no-audio",               # Disable audio (Fixes 90% of clock sync issues)
            "--drop-late-frames",       # Drop bad frames instead of pausing
            "--skip-frames",            # Skip decoding if CPU is busy
            "--avcodec-fast"            # Speed optimization
            # Removed: "--clock-synchro=0" (This was causing the crash)
        )
        
        self.player = self.vlc_instance.media_player_new()
        url = "udp://@:8554"
        
        # Recording Setup
        if self.record_video.get():
            fn = f"race_{datetime.now().strftime('%Y%m%d_%H%M%S')}.mp4"
            # caching=0 on output too
            sout = f"#duplicate{{dst=display,dst=std{{access=file,mux=mp4,dst={fn},caching=0}}}}"
            media = self.vlc_instance.media_new(url, f":sout={sout}")
            self.log_message(f"Recording: {fn}")
        else:
            media = self.vlc_instance.media_new(url)
            
        self.player.set_media(media)
        
        if platform.system() == "Windows": 
            self.player.set_hwnd(self.video_panel.winfo_id())
        else: 
            self.player.set_xwindow(self.video_panel.winfo_id())
            
        self.player.play()

    def stop_video(self):
        if self.player: self.player.stop(); self.player = None

    def send_values(self):
        v = {k: val.get() for k, val in self.entries.items()}
        v["mode"] = self.mode_map.get(self.mode_combo.get(), "0")
        self.client.send(";".join([f"{k}={val}" for k, val in v.items()]) + ";\n")
        save_last_values(v)

    def log_message(self, msg): self.log.insert(tk.END, msg+"\n"); self.log.see(tk.END)
    def clear_csv(self): 
        with open(self.csv_name_entry.get(), "w", newline="") as f: csv.writer(f).writerow(CSV_COLUMNS)

    def parse_received(self, msg):
        try:
            parsed = {p.split("=")[0].strip(): p.split("=")[1].strip() for p in msg.split(";") if "=" in p}
            self.root.after(0, lambda: self.update_gui(parsed))
            if self.log_to_csv.get(): self.log_data(parsed)
            self.update_data_arrays(parsed)
        except: pass

    def update_gui(self, parsed):
        try:
            s = float(parsed.get("speed", 0))
            c = float(parsed.get("centerpoint", 320))
            a = float(parsed.get("area", 0))
            ss = int(parsed.get("start_stop", 0))

            if ss == 1 and not self.on_line_previously:
                now = time.time()
                if (now - self.last_detected_time) > 3.0:
                    dur = now - self.last_lap_start_time
                    self.last_lap_start_time = now; self.last_detected_time = now; self.current_lap += 1
                    self.lbl_lap.config(text=str(self.current_lap)); self.lbl_time.config(text=f"{dur:.2f}s")
            self.on_line_previously = (ss == 1)
            self.lbl_speed.config(text=f"{s:.0f}")

            if self.track_map_obj: self.track_map_obj.update(s, c, a, self.current_lap)
        except: pass

    def log_data(self, p):
        row = [datetime.now().strftime("%H:%M:%S.%f")] + [p.get(c, "") for c in CSV_COLUMNS[1:]]
        with open(self.csv_name_entry.get(), "a", newline="") as f: csv.writer(f).writerow(row)

    def update_data_arrays(self, p):
        try:
            self.graph_time_data.append(time.time())
            self.graph_center_data.append(float(p.get("centerpoint", 0)))
            self.graph_speed_data.append(float(p.get("speed", 0)))
            self.graph_area_data.append(float(p.get("area", 0)))
        except: pass

    def animate_graph(self):
        # 1. Safety Check: If main window is closed, stop the loop
        try:
            if not self.root.winfo_exists():
                return
        except:
            return

        # 2. Update Graph Window if it exists
        if (self.graph_window and self.graph_window.winfo_exists() and 
            hasattr(self, 'ax3')):
            
            try:
                # Clear everything
                self.ax1.clear()
                self.ax2.clear()
                self.ax3.clear()
                
                # --- APPLY TITLES & FORMATTING (Even if no data) ---
                self.ax1.set_title("Motor Speed", fontsize=10, fontweight='bold')
                self.ax1.set_ylabel("cm/s")
                self.ax1.grid(True, alpha=0.3)
                
                self.ax2.set_title("Track Position", fontsize=10, fontweight='bold')
                self.ax2.set_ylabel("Pixels")
                self.ax2.axhline(320, color='r', linestyle='--', alpha=0.5, label="Center")
                self.ax2.grid(True, alpha=0.3)
                
                self.ax3.set_title("Line Visibility (Area)", fontsize=10, fontweight='bold')
                self.ax3.set_ylabel("Pixels²")
                self.ax3.set_xlabel("Time (s)")
                self.ax3.grid(True, alpha=0.3)
                
                # --- PLOT DATA (Only if data exists) ---
                if len(self.graph_time_data) > 1:
                    # Sync X-axis (Time)
                    t = np.array(self.graph_time_data[-100:]) - self.graph_time_data[-100]
                    s = self.graph_speed_data[-100:]
                    c = self.graph_center_data[-100:]
                    a = self.graph_area_data[-100:]
                    
                    self.ax1.plot(t, s, 'g', label="Speed")
                    self.ax1.legend(loc="upper right", fontsize="x-small")
                    
                    self.ax2.plot(t, c, 'b', label="Car")
                    self.ax2.legend(loc="upper right", fontsize="x-small")
                    
                    self.ax3.plot(t, a, 'orange', label="Area")
                    self.ax3.legend(loc="upper right", fontsize="x-small")
                    
                self.canvas_graph.draw()
            except Exception as e:
                # If something goes wrong (e.g. window closing mid-draw), just ignore it
                pass

        # 3. Schedule next loop only if root still exists
        if self.root.winfo_exists():
            self.root.after(200, self.animate_graph)

    def animate_map(self):
        # Safety Check
        try:
            if not self.root.winfo_exists():
                return
        except:
            return

        # Update Map
        if self.track_map_obj and self.track_map_obj.window.winfo_exists():
            try:
                self.track_map_obj.draw()
            except:
                pass
        
        # Schedule next
        if self.root.winfo_exists():
            self.root.after(200, self.animate_map)
    def run_analysis(self):
        # Pass the data collected so far
        analyzer = LapAnalyzer(self.graph_center_data, self.graph_area_data)
        report = analyzer.analyze()
        messagebox.showinfo("PID Recommendation", report)