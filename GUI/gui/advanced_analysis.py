import numpy as np

class LapAnalyzer:
    def __init__(self, center_data, area_data, speed_data=None):
        # We now accept speed_data as well
        self.center_data = center_data
        self.area_data = area_data
        self.speed_data = speed_data if speed_data else []
        self.TARGET = 320

    def analyze(self):
        if len(self.center_data) < 50:
            return "Not enough data to analyze. Drive more!"

        # Convert to numpy for fast math
        centers = np.array(self.center_data)
        errors = centers - self.TARGET
        abs_errors = np.abs(errors)
        
        # --- 1. BASIC STATS ---
        bias = np.mean(errors)
        avg_error = np.mean(abs_errors)
        
        recommendations = []
        status = "OK"

        # --- 2. SERVO BIAS CHECK ---
        if abs(bias) > 15:
            direction = "RIGHT" if bias > 0 else "LEFT"
            recommendations.append(f"!! MECHANICAL: Car pulls {direction} (Bias {bias:.0f}px)")
            recommendations.append("   -> Fix Servo Trim or straight-line code.")
            status = "BIAS ERROR"

        # --- 3. FRICTION / BRAKING ANALYSIS ---
        # Only if we have speed data
        if len(self.speed_data) == len(self.center_data):
            speeds = np.array(self.speed_data)
            max_speed = np.max(speeds)
            
            # Find points where we are "Cornering Hard" (Error > 100px)
            # This creates a mask of True/False values
            cornering_mask = abs_errors > 100
            
            # Count how many points are in this dangerous zone
            corner_points = np.sum(cornering_mask)
            
            if corner_points > 5:
                # Calculate average speed ONLY during hard cornering
                avg_corner_speed = np.mean(speeds[cornering_mask])
                
                # The Ratio: CornerSpeed / MaxSpeed
                # 1.0 = No braking (Bad), 0.5 = Slowed down by half (Good)
                braking_ratio = avg_corner_speed / max_speed if max_speed > 0 else 0
                
                if braking_ratio > 0.85:
                    status = "DANGEROUS"
                    recommendations.append("!! BRAKING FAILURE: Car is too fast in corners.")
                    recommendations.append(f"   -> Corner Speed: {avg_corner_speed:.0f} (Ratio: {braking_ratio:.2f})")
                    recommendations.append("   -> INCREASE 'brake_weight' or 'speedgamma'")
                elif braking_ratio < 0.4:
                    recommendations.append("- BRAKING TOO HARD: You are parking in corners.")
                    recommendations.append("   -> DECREASE 'brake_weight' to carry more momentum.")
            else:
                # If we never had high error, the car is driving perfectly (or too slow generally)
                pass

        # --- 4. OSCILLATION / WOBBLE ---
        zero_crossings = np.where(np.diff(np.sign(errors)))[0]
        wobble_count = len(zero_crossings)
        
        if wobble_count > (len(centers) / 8):
            recommendations.append("- UNSTABLE: Too much wobble.")
            recommendations.append("   -> DECREASE 'P' or INCREASE 'D'")

        # --- FINAL REPORT GENERATION ---
        if len(recommendations) == 0:
            return f"Analysis: EXCELLENT\n\nCar is tracking well.\nBias: {bias:.1f}px\nAvg Error: {avg_error:.1f}px"

        report = f"Analysis: {status}\n"
        report += f"Avg Error: {avg_error:.1f}px | Bias: {bias:.1f}px\n"
        report += "-"*30 + "\n"
        for rec in recommendations:
            report += rec + "\n"

        return report