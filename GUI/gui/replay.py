import tkinter as tk
from tkinter import ttk, filedialog, messagebox
import pandas as pd
import cv2
from PIL import Image, ImageTk
import matplotlib.pyplot as plt
from matplotlib.backends.backend_tkagg import FigureCanvasTkAgg
import numpy as np
import os    
import glob
from advanced_analysis import LapAnalyzer

class ReplayApp:
    def __init__(self, root):
        self.root = root
        self.root.title("Race Replay Analyzer (4K Edition)")
        
        # --- 1. DYNAMIC SCREEN SCALING ---
        # Get screen dimensions
        screen_width = self.root.winfo_screenwidth()
        screen_height = self.root.winfo_screenheight()
        
        # Set window to 80% of screen size
        w = int(screen_width * 0.8)
        h = int(screen_height * 0.8)
        self.root.geometry(f"{w}x{h}")
        
        # Define high-res fonts
        self.font_btn = ("Arial", 12, "bold")
        self.font_lbl = ("Arial", 12)
        
        # State
        self.playing = False
        self.video_cap = None
        self.df = None 
        self.total_frames = 0
        self.fps = 30
        self.current_frame = 0
        
        self.create_layout()
        self.root.after(500, self.auto_load_defaults)

    def create_layout(self):
        # Top Toolbar (Increased padding for 4K)
        toolbar = tk.Frame(self.root, bg="#222", pady=10)
        toolbar.pack(fill=tk.X)
        
        btn_style = {"bg": "#444", "fg": "white", "relief": "flat", "padx": 15, "pady": 5, "font": self.font_btn}
        
        tk.Button(toolbar, text="Load CSV", command=self.load_csv_dialog, **btn_style).pack(side=tk.LEFT, padx=10)
        tk.Button(toolbar, text="Load Video", command=self.load_video_dialog, **btn_style).pack(side=tk.LEFT, padx=10)
        
        self.btn_analyze = tk.Button(toolbar, text="Run Analysis", command=self.run_analysis_report, 
                                     bg="#0055ff", fg="white", relief="flat", padx=15, pady=5, font=self.font_btn, state=tk.DISABLED)
        self.btn_analyze.pack(side=tk.LEFT, padx=30)

        self.btn_play = tk.Button(toolbar, text="PLAY", command=self.toggle_play, state=tk.DISABLED, 
                                  bg="green", fg="white", padx=20, pady=5, font=self.font_btn)
        self.btn_play.pack(side=tk.LEFT, padx=30)
        
        self.lbl_status = tk.Label(toolbar, text="Scanning...", bg="#222", fg="lightgray", font=self.font_lbl)
        self.lbl_status.pack(side=tk.LEFT, padx=30)
        
        # Main Content
        content = tk.Frame(self.root, bg="#111")
        content.pack(fill=tk.BOTH, expand=True)
        
        # --- LEFT: VIDEO AREA (Dynamic Scaling) ---
        # We use a frame container that expands
        self.video_container = tk.Frame(content, bg="black")
        self.video_container.pack(side=tk.LEFT, fill=tk.BOTH, expand=True, padx=10, pady=10)
        
        self.video_label = tk.Label(self.video_container, bg="black", text="No Video Loaded", fg="#555", font=("Arial", 20))
        self.video_label.pack(fill=tk.BOTH, expand=True)
        # Bind resize event to auto-scale video
        self.video_container.bind("<Configure>", self.on_resize_video)
        
        # --- RIGHT: GRAPHS (Fixed Width, High DPI) ---
        # Width increased to 600 for better visibility
        right_panel = tk.Frame(content, width=650, bg="white")
        right_panel.pack(side=tk.RIGHT, fill=tk.Y)
        right_panel.pack_propagate(False) # Force fixed width
        
        # DPI=100 ensures text is crisp on 4K
        self.fig, (self.ax_speed, self.ax_map) = plt.subplots(2, 1, figsize=(6, 10), dpi=100)
        self.fig.tight_layout(pad=4.0)
        
        self.canvas = FigureCanvasTkAgg(self.fig, master=right_panel)
        self.canvas.get_tk_widget().pack(fill=tk.BOTH, expand=True)
        
        # Scrubber
        self.slider = ttk.Scale(self.root, from_=0, to=100, command=self.on_seek)
        self.slider.pack(fill=tk.X, padx=20, pady=20)

    def auto_load_defaults(self):
        self.lbl_status.config(text="Auto-loading...")
        if os.path.exists("telemetry.csv"):
            self.load_csv_file("telemetry.csv")
        list_of_files = glob.glob('race_*.mp4') 
        if list_of_files:
            self.load_video_file(max(list_of_files, key=os.path.getctime))

    # --- CSV LOGIC ---
    def load_csv_dialog(self):
        path = filedialog.askopenfilename(filetypes=[("CSV Files", "*.csv")])
        if path: self.load_csv_file(path)

    def load_csv_file(self, path):
        try:
            self.df = pd.read_csv(path)
            try:
                self.df['dt_obj'] = pd.to_datetime(self.df['timestamp'], format='%H:%M:%S.%f')
                start = self.df['dt_obj'].iloc[0]
                self.df['rel_time'] = (self.df['dt_obj'] - start).dt.total_seconds()
            except:
                self.df['rel_time'] = self.df.index * (1.0/30.0)

            self.calculate_track_shape()
            self.plot_static_graphs()
            self.btn_analyze.config(state=tk.NORMAL)
            print(f"Loaded: {path}")
        except Exception as e:
            messagebox.showerror("Error", str(e))

    # --- VIDEO LOGIC ---
    def load_video_dialog(self):
        path = filedialog.askopenfilename(filetypes=[("MP4 Files", "*.mp4")])
        if path: self.load_video_file(path)

    def load_video_file(self, path):
        self.video_cap = cv2.VideoCapture(path)
        if not self.video_cap.isOpened(): return
        
        self.total_frames = int(self.video_cap.get(cv2.CAP_PROP_FRAME_COUNT))
        self.fps = self.video_cap.get(cv2.CAP_PROP_FPS) or 30
        
        self.slider.config(to=self.total_frames)
        self.btn_play.config(state=tk.NORMAL)
        self.lbl_status.config(text=f"Loaded: {os.path.basename(path)}")
        self.update_frame()

    # --- RESIZING & DISPLAY ---
    def on_resize_video(self, event):
        # When window resizes, update frame immediately to fit new size
        if not self.playing:
            self.update_frame()

    def update_frame(self):
        if not self.video_cap: return
        
        # If playing, read next frame. If paused/resizing, keep current.
        if self.playing:
            ret, frame = self.video_cap.read()
            if not ret: return
            self.last_frame = cv2.cvtColor(frame, cv2.COLOR_BGR2RGB)
        elif not hasattr(self, 'last_frame'):
            # Initial load
            ret, frame = self.video_cap.read()
            if ret: self.last_frame = cv2.cvtColor(frame, cv2.COLOR_BGR2RGB)
            else: return

        # DYNAMIC SCALING LOGIC
        # Get current size of the container
        container_w = self.video_container.winfo_width()
        container_h = self.video_container.winfo_height()
        
        # Avoid crash on startup (size 1x1)
        if container_w < 10 or container_h < 10: return

        img_h, img_w, _ = self.last_frame.shape
        
        # Calculate aspect ratio
        aspect = img_w / img_h
        
        # Determine scale to fit within container
        if container_w / container_h > aspect:
            # Container is wider than video -> fit to height
            new_h = container_h
            new_w = int(new_h * aspect)
        else:
            # Container is taller than video -> fit to width
            new_w = container_w
            new_h = int(new_w / aspect)
            
        resized = cv2.resize(self.last_frame, (new_w, new_h))
        img = ImageTk.PhotoImage(Image.fromarray(resized))
        self.video_label.config(image=img)
        self.video_label.image = img 
            
        # Update Markers
        if self.df is not None:
            vid_time = self.current_frame / self.fps
            idx = (np.abs(self.df['rel_time'] - vid_time)).argmin()
            row = self.df.iloc[idx]
            self.speed_marker.set_data([row['rel_time']], [row['speed']])
            self.map_marker.set_data([row['map_x']], [row['map_y']])
            self.canvas.draw()

    # --- TRACK CALC ---
    def calculate_track_shape(self):
        if self.df is None: return
        x = [0]; y = [0]; heading = 0
        speeds = self.df.get('speed', pd.Series([0]*len(self.df))).values
        centers = self.df.get('centerpoint', pd.Series([320]*len(self.df))).values
        times = self.df['rel_time'].values
        
        for i in range(1, len(self.df)):
            dt = times[i] - times[i-1]
            if dt > 1.0: dt = 0.0
            turn = (centers[i] - 320) * 0.8 * speeds[i] * 0.001
            heading += turn * dt
            rad = np.radians(heading)
            dist = speeds[i] * dt * 0.1
            x.append(x[-1] + dist * np.sin(rad))
            y.append(y[-1] + dist * np.cos(rad))
        self.df['map_x'] = x
        self.df['map_y'] = y

    def plot_static_graphs(self):
        if self.df is None: return
        
        # Use larger fonts for titles on 4K
        title_font = {'fontsize': 14, 'fontweight': 'bold'}
        
        self.ax_speed.clear()
        self.ax_speed.set_title("Speed Analysis", **title_font)
        self.ax_speed.plot(self.df['rel_time'], self.df['speed'], color='lightgray', linewidth=2)
        self.ax_speed.set_ylabel("Speed (cm/s)", fontsize=12)
        self.ax_speed.grid(True, alpha=0.3)
        self.speed_marker, = self.ax_speed.plot([], [], 'ro', markersize=10) # Bigger dot

        self.ax_map.clear()
        self.ax_map.set_title("Track Reconstruction", **title_font)
        self.ax_map.plot(self.df['map_x'], self.df['map_y'], color='lightgray', linewidth=2)
        self.ax_map.axis('equal')
        self.ax_map.grid(False)
        self.map_marker, = self.ax_map.plot([], [], 'ro', markersize=10) # Bigger dot
        
        self.canvas.draw()

    # --- CONTROLS ---
    def run_analysis_report(self):
        if self.df is None: return
        c = self.df['centerpoint'].values
        a = self.df.get('area', pd.Series([0]*len(self.df))).values
        s = self.df.get('speed', pd.Series([0]*len(self.df))).values
        analyzer = LapAnalyzer(c, a, s)
        messagebox.showinfo("Race Engineer Report", analyzer.analyze())

    def toggle_play(self):
        self.playing = not self.playing
        self.btn_play.config(text="PAUSE" if self.playing else "PLAY")
        if self.playing: self.play_loop()

    def play_loop(self):
        if self.playing and self.video_cap.isOpened():
            self.current_frame += 1
            if self.current_frame >= self.total_frames:
                self.playing = False
                self.btn_play.config(text="PLAY")
                return
            self.slider.set(self.current_frame)
            self.update_frame()
            self.root.after(int(1000/self.fps), self.play_loop)

    def on_seek(self, val):
        self.current_frame = int(float(val))
        if self.video_cap:
            self.video_cap.set(cv2.CAP_PROP_POS_FRAMES, self.current_frame)
            self.playing = False # Pause when scrubbing
            self.btn_play.config(text="PLAY")
            self.update_frame()

if __name__ == "__main__":
    root = tk.Tk()
    app = ReplayApp(root)
    root.mainloop()