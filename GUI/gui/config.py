import json
import os

CONFIG_FILE = "config.json"
LAST_VALUES_FILE = "last_values.json"

# Master list of CSV columns to ensure data integrity

CSV_COLUMNS = [
    "timestamp", "speed", "centerpoint", "area",
    "lap", "lap_time",  # <--- ADD THESE TWO
    "P_steering", "I_steering", "D_steering",
    "P_accel", "I_accel", "D_accel",
    "mode"
]

def load_config():
    if os.path.exists(CONFIG_FILE):
        try:
            with open(CONFIG_FILE, "r") as f:
                return json.load(f)
        except:
            pass
    return {}

def save_config(ip, port):
    with open(CONFIG_FILE, "w") as f:
        json.dump({"ip": ip, "port": port}, f)

def load_last_values():
    if os.path.exists(LAST_VALUES_FILE):
        try:
            with open(LAST_VALUES_FILE, "r") as f:
                return json.load(f)
        except:
            pass
    return {}

def save_last_values(values):
    with open(LAST_VALUES_FILE, "w") as f:
        json.dump(values, f)