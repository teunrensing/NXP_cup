import numpy as np

class LapAnalyzer:
    def __init__(self, center_data, area_data):
        self.center_data = center_data
        self.area_data = area_data
        self.TARGET = 320

    def analyze(self):
        if len(self.center_data) < 50:
            return "Not enough data to analyze. Drive more!"

        # Convert to numpy array for math
        data = np.array(self.center_data)
        
        # 1. Calculate Error (Distance from 320)
        errors = data - self.TARGET
        abs_errors = np.abs(errors)
        
        # 2. Calculate "Wobble" (Zero Crossings)
        # Check how often the sign changes (negative to positive or vice versa)
        zero_crossings = np.where(np.diff(np.sign(errors)))[0]
        wobble_count = len(zero_crossings)
        
        # 3. Calculate Statistics
        avg_error = np.mean(abs_errors)
        max_error = np.max(abs_errors)
        
        # --- DECISION LOGIC ---
        recommendations = []
        status = "OK"

        # CASE A: High Frequency Oscillation (Wobble)
        # If we cross the center line more than 15 times in the dataset (assuming ~100-200 points)
        if wobble_count > 20:
            status = "UNSTABLE"
            recommendations.append("- DECREASE 'P' (Steering is too twitchy)")
            recommendations.append("- INCREASE 'D' (To dampen the wobble)")

        # CASE B: High Average Error (Lazy Steering)
        # If average error is high but wobble is low, the car isn't turning hard enough
        elif avg_error > 40:
            status = "UNDERSTEER"
            recommendations.append("- INCREASE 'P' (Steering is too weak)")
            recommendations.append("- Check 'Aim Weight Far' (Look further ahead)")

        # CASE C: Huge Spikes (Late Reaction)
        # If average is fine, but we have massive spikes
        if max_error > 150:
            recommendations.append("- INCREASE 'D' (React faster to sudden changes)")
            recommendations.append("- INCREASE 'Aim Weight Far' (Anticipate corners)")

        # CASE D: Perfect?
        if len(recommendations) == 0:
            return f"Analysis: EXCELLENT\n\nYour tune looks solid.\nAvg Error: {avg_error:.1f}px"

        # Format Report
        report = f"Analysis: {status}\n"
        report += f"Avg Error: {avg_error:.1f}px\n"
        report += f"Wobble Count: {wobble_count}\n\n"
        report += "RECOMMENDATIONS:\n"
        for rec in recommendations:
            report += rec + "\n"

        return report