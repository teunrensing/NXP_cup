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

class ReplayApp:
    def __init__(self, root):
        self.root = root
        self.root.title("Race Replay & Ghost Analyzer")
        self.root.geometry("1400x850")
        
        # State
        self.playing = False
        self.video_cap = None
        self.df = None          # Main Data (Video sync)
        self.df_ghost = None    # Ghost Data (Comparison)
        
        self.total_frames = 0
        self.fps = 30
        self.current_frame = 0
        
        self.create_layout()
        
        # Auto-load defaults
        self.root.after(500, self.auto_load_defaults)

    def create_layout(self):
        # Top Toolbar
        toolbar = tk.Frame(self.root, bg="#333", pady=5)
        toolbar.pack(fill=tk.X)
        
        btn_style = {"bg": "#555", "fg": "white", "relief": "flat", "padx": 10}
        
        tk.Button(toolbar, text="1. Load Main CSV", command=self.load_csv_dialog, **btn_style).pack(side=tk.LEFT, padx=5)
        tk.Button(toolbar, text="2. Load Video", command=self.load_video_dialog, **btn_style).pack(side=tk.LEFT, padx=5)
        
        # --- NEW: Ghost Button ---
        tk.Button(toolbar, text="3. Load Ghost CSV", command=self.load_ghost_dialog, bg="#6a0dad", fg="white", relief="flat", padx=10).pack(side=tk.LEFT, padx=20)
        # -------------------------
        
        self.btn_play = tk.Button(toolbar, text="Play", command=self.toggle_play, state=tk.DISABLED, bg="green", fg="white", padx=15)
        self.btn_play.pack(side=tk.LEFT, padx=20)
        
        self.lbl_status = tk.Label(toolbar, text="Scanning...", bg="#333", fg="lightgray")
        self.lbl_status.pack(side=tk.LEFT, padx=20)
        
        # Content
        content = tk.Frame(self.root)
        content.pack(fill=tk.BOTH, expand=True)
        
        # Video
        self.video_label = tk.Label(content, bg="black", text="No Video Loaded")
        self.video_label.pack(side=tk.LEFT, fill=tk.BOTH, expand=True)
        
        # Graphs
        right_panel = tk.Frame(content, width=500, bg="white")
        right_panel.pack(side=tk.RIGHT, fill=tk.Y)
        
        self.fig, (self.ax_speed, self.ax_map) = plt.subplots(2, 1, figsize=(5, 8))
        self.fig.tight_layout(pad=3.0)
        self.canvas = FigureCanvasTkAgg(self.fig, master=right_panel)
        self.canvas.get_tk_widget().pack(fill=tk.BOTH, expand=True)
        
        # Scrubber
        self.slider = ttk.Scale(self.root, from_=0, to=100, command=self.on_seek)
        self.slider.pack(fill=tk.X, padx=10, pady=10)

    def auto_load_defaults(self):
        self.lbl_status.config(text="Auto-loading...")
        # 1. Load default CSV
        if os.path.exists("telemetry.csv"):
            self.load_csv_file("telemetry.csv")
        
        # 2. Find newest video
        list_of_files = glob.glob('race_*.mp4') 
        if list_of_files:
            latest_file = max(list_of_files, key=os.path.getctime)
            self.load_video_file(latest_file)
        else:
            self.lbl_status.config(text="No video found.")

    # --- LOADING LOGIC ---
    def process_dataframe(self, path):
        """Helper to load and process a CSV file"""
        try:
            df = pd.read_csv(path)
            # Time Sync: Align t=0 to the first row of the CSV
            try:
                df['dt_obj'] = pd.to_datetime(df['timestamp'], format='%H:%M:%S.%f')
                start = df['dt_obj'].iloc[0]
                df['rel_time'] = (df['dt_obj'] - start).dt.total_seconds()
            except:
                # Fallback if no timestamps
                df['rel_time'] = df.index * (1.0/30.0)
            
            # Reconstruct Path (Dead Reckoning)
            self.calculate_track_shape(df)
            return df
        except Exception as e:
            messagebox.showerror("Error", f"Failed to load: {e}")
            return None

    def load_csv_dialog(self):
        path = filedialog.askopenfilename(filetypes=[("CSV Files", "*.csv")])
        if path: self.load_csv_file(path)

    def load_csv_file(self, path):
        self.df = self.process_dataframe(path)
        if self.df is not None:
            self.plot_static_graphs()
            self.lbl_status.config(text=f"Main Loaded: {os.path.basename(path)}")

    def load_ghost_dialog(self):
        path = filedialog.askopenfilename(filetypes=[("CSV Files", "*.csv")])
        if path:
            self.df_ghost = self.process_dataframe(path)
            if self.df_ghost is not None:
                self.plot_static_graphs()
                self.lbl_status.config(text=f"Ghost Loaded: {os.path.basename(path)}")

    def load_video_dialog(self):
        path = filedialog.askopenfilename(filetypes=[("MP4 Files", "*.mp4")])
        if path: self.load_video_file(path)

    def load_video_file(self, path):
        self.video_cap = cv2.VideoCapture(path)
        if not self.video_cap.isOpened(): return
        
        self.total_frames = int(self.video_cap.get(cv2.CAP_PROP_FRAME_COUNT))
        self.fps = self.video_cap.get(cv2.CAP_PROP_FPS)
        if self.fps == 0: self.fps = 30
        
        self.slider.config(to=self.total_frames)
        self.btn_play.config(state=tk.NORMAL)
        self.update_frame()

    # --- MATH & PLOTTING ---
    def calculate_track_shape(self, df):
        x = [0]; y = [0]; heading = 0
        speeds = df.get('speed', pd.Series([0]*len(df))).values
        centers = df.get('centerpoint', pd.Series([320]*len(df))).values
        times = df['rel_time'].values
        
        STEERING_GAIN = 0.8; SPEED_SCALE = 0.1
        
        for i in range(1, len(df)):
            dt = times[i] - times[i-1]
            if dt > 1.0: dt = 0.0
            error = centers[i] - 320
            turn_rate = error * STEERING_GAIN * speeds[i] * 0.001
            heading += turn_rate * dt
            rad = np.radians(heading)
            dist = speeds[i] * dt * SPEED_SCALE
            x.append(x[-1] + (dist * np.sin(rad)))
            y.append(y[-1] + (dist * np.cos(rad)))
            
        df['map_x'] = x; df['map_y'] = y

    def plot_static_graphs(self):
        self.ax_speed.clear()
        self.ax_speed.set_title("Speed Comparison", fontsize=10, fontweight='bold')
        self.ax_speed.grid(True, alpha=0.3)
        self.ax_speed.set_ylabel("Speed (cm/s)")

        self.ax_map.clear()
        self.ax_map.set_title("Track Lines", fontsize=10, fontweight='bold')
        self.ax_map.axis('equal')
        self.ax_map.grid(False)

        # Plot Main Run (Green)
        if self.df is not None:
            self.ax_speed.plot(self.df['rel_time'], self.df['speed'], color='green', alpha=0.6, label="Main")
            self.ax_map.plot(self.df['map_x'], self.df['map_y'], color='gray', alpha=0.5, label="Main Path")
            # Markers
            self.speed_marker, = self.ax_speed.plot([], [], 'go', markersize=8, markeredgecolor='black')
            self.map_marker, = self.ax_map.plot([], [], 'go', markersize=8, markeredgecolor='black')

        # Plot Ghost Run (Purple Dashed)
        if self.df_ghost is not None:
            self.ax_speed.plot(self.df_ghost['rel_time'], self.df_ghost['speed'], color='purple', linestyle='--', alpha=0.6, label="Ghost")
            self.ax_map.plot(self.df_ghost['map_x'], self.df_ghost['map_y'], color='purple', linestyle=':', alpha=0.3)
            # Ghost Markers (Hollow)
            self.ghost_speed_marker, = self.ax_speed.plot([], [], 'o', color='none', markeredgecolor='purple', markersize=8, markeredgewidth=2)
            self.ghost_map_marker, = self.ax_map.plot([], [], 'o', color='none', markeredgecolor='purple', markersize=8, markeredgewidth=2)

        if self.df is not None or self.df_ghost is not None:
            self.ax_speed.legend(loc="upper right", fontsize="x-small")
        
        self.canvas.draw()

    # --- UPDATE LOOP ---
    def update_frame(self):
        if not self.video_cap: return
        ret, frame = self.video_cap.read()
        if ret:
            frame = cv2.cvtColor(frame, cv2.COLOR_BGR2RGB)
            h, w, _ = frame.shape
            display_h = 500
            scale = display_h / h
            frame = cv2.resize(frame, (int(w * scale), display_h))
            img = ImageTk.PhotoImage(Image.fromarray(frame))
            self.video_label.config(image=img); self.video_label.image = img 
            
        # Time Sync
        vid_time = self.current_frame / self.fps
        
        # Update Main Markers
        if self.df is not None:
            idx = (np.abs(self.df['rel_time'] - vid_time)).argmin()
            row = self.df.iloc[idx]
            self.speed_marker.set_data([row['rel_time']], [row['speed']])
            self.map_marker.set_data([row['map_x']], [row['map_y']])
        
        # Update Ghost Markers
        if self.df_ghost is not None:
            # Ghost runs might be shorter/longer, so we clamp the index
            idx_g = (np.abs(self.df_ghost['rel_time'] - vid_time)).argmin()
            if idx_g < len(self.df_ghost):
                row_g = self.df_ghost.iloc[idx_g]
                self.ghost_speed_marker.set_data([row_g['rel_time']], [row_g['speed']])
                self.ghost_map_marker.set_data([row_g['map_x']], [row_g['map_y']])
        
        self.canvas.draw()

    # --- CONTROLS ---
    def toggle_play(self):
        self.playing = not self.playing
        self.btn_play.config(text="Pause" if self.playing else "Play")
        if self.playing: self.play_loop()

    def play_loop(self):
        if self.playing and self.video_cap.isOpened():
            self.current_frame += 1
            if self.current_frame >= self.total_frames:
                self.playing = False; self.btn_play.config(text="Play"); return
            self.slider.set(self.current_frame)
            self.update_frame()
            self.root.after(int(1000/self.fps), self.play_loop)

    def on_seek(self, val):
        self.current_frame = int(float(val))
        if self.video_cap:
            self.video_cap.set(cv2.CAP_PROP_POS_FRAMES, self.current_frame)
            self.update_frame()

if __name__ == "__main__":
    root = tk.Tk()
    app = ReplayApp(root)
    root.mainloop()