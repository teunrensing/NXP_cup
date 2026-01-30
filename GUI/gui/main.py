import tkinter as tk
from tkinter import simpledialog
from config import load_config
from gui import App

if __name__ == "__main__":
    root = tk.Tk()
    root.withdraw()
    
    config = load_config()
    # Default to localhost for testing, change to 192.168.1.xxx for real car
    ip = simpledialog.askstring("IP", "IP Address:", initialvalue=config.get("ip", "192.168.137.1"))
    port = simpledialog.askstring("Port", "Port:", initialvalue=config.get("port", "5000"))
    
    if ip and port:
        root.deiconify()
        app = App(root, ip, int(port))
        root.mainloop()