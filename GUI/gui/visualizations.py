import tkinter as tk
import time
import numpy as np
import matplotlib.pyplot as plt
from matplotlib.backends.backend_tkagg import FigureCanvasTkAgg

class TrackMap:
    def __init__(self, master):
        # Create a separate popup window
        self.window = tk.Toplevel(master)
        self.window.title("Live Track Map")
        # Default size, will be overridden by the snapper
        self.window.geometry("500x400") 
        self.window.configure(bg="black")
        
        self.fig, self.ax = plt.subplots(figsize=(5, 4))
        self.ax.set_facecolor('black')
        self.canvas = FigureCanvasTkAgg(self.fig, master=self.window)
        self.canvas.get_tk_widget().pack(fill=tk.BOTH, expand=True)
        
        # Physics State
        self.heading = 0.0
        self.last_time = time.time()
        self.STEERING_GAIN = 0.8
        self.SPEED_SCALE = 0.1
        
        # Lap Management
        self.current_lap = 0
        self.lap_colors = ['#00FF00', '#FF0000', '#0088FF', '#FFFF00', '#FF00FF', '#00FFFF', '#FFFFFF']
        self.current_x = [0]
        self.current_y = [0]
        self.completed_laps = []

    def update(self, speed, centerpoint, area, lap):
        current_time = time.time()
        dt = current_time - self.last_time
        self.last_time = current_time
        if dt > 1.0: dt = 0.0
        
        if lap > self.current_lap:
            if len(self.current_x) > 10:
                c_index = self.current_lap % len(self.lap_colors)
                saved = {'x': list(self.current_x), 'y': list(self.current_y), 
                         'color': self.lap_colors[c_index]}
                self.completed_laps.append(saved)
                if len(self.completed_laps) > 5: self.completed_laps.pop(0)

            self.current_x = [0]; self.current_y = [0]
            self.heading = 0.0; self.current_lap = lap

        error = centerpoint - 320
        turn_rate = error * self.STEERING_GAIN * speed * 0.001
        self.heading += turn_rate * dt
        
        rad = np.radians(self.heading)
        dist = speed * dt * self.SPEED_SCALE
        
        self.current_x.append(self.current_x[-1] + (dist * np.sin(rad)))
        self.current_y.append(self.current_y[-1] + (dist * np.cos(rad)))

    def draw(self):
        try:
            if not self.window.winfo_exists(): return
        except: return

        self.ax.clear()
        for s in self.completed_laps:
            self.ax.plot(s['x'], s['y'], color=s['color'], alpha=0.3, linewidth=1, linestyle='--')

        cur_color = self.lap_colors[self.current_lap % len(self.lap_colors)]
        if len(self.current_x) > 1:
            self.ax.plot(self.current_x, self.current_y, color=cur_color, linewidth=2)
            self.ax.plot(self.current_x[-1], self.current_y[-1], 'wo', markersize=6) 

        self.ax.set_facecolor('black')
        self.ax.axis('equal')
        self.ax.grid(False)
        self.canvas.draw()