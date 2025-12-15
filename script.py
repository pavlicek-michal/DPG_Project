import subprocess
import re
import sys
import statistics
from collections import defaultdict

# ================= CONFIGURATION =================
# 1. How many times to repeat each test?
ITERATIONS = 1

# 2. List of scenes to test
SCENES = [
    "A10_B.view",
    "Armadillo.view",
    "city_B.view",
    "conference_B.view",
    "sibenik_B.view", 
    "asianDragon_B.view",
    "sponza.view",
    "powerplant.view",
    "hairball.view",
    "erato.view",
]
"""
SCENES = [
    "sibenik_B.view"
]"""

# 3. Path setup
EXEC_DIR = "data2025"
BINARY_PATH = "../build-release/nanogolem"
GLOBAL_ENV = "-Eglobal.env"

# =================================================

def run_simulation(scene, use_optimization):
    """Runs a single instance of NanoGOLEM."""
    
    cmd = [BINARY_PATH, GLOBAL_ENV, scene]
    
    if use_optimization:
        cmd.append("-tInsertionBVH")
    
    try:
        result = subprocess.run(
            cmd,
            cwd=EXEC_DIR,
            capture_output=True,
            text=True
        )
        if result.returncode != 0:
            print(f"  [Error] Run failed for {scene} (Opt={use_optimization})")
            return None
        return result.stdout
    except Exception as e:
        print(f"  [Error] Exception: {e}")
        return None

def parse_metrics(output):
    """Extracts scalar values from the output log."""
    data = {}
    
    # Regex patterns for key metrics
    patterns = {
        "T_B": r"Building up ASDS is finished, real time =\s+([0-9.]+)",
        "T_R": r"#RaytraceTime\s+([0-9.]+)",
        "N_Q": r"primTotal=\s+([0-9]+)",
        "SAH": r"SAH.Final=\s+([0-9.]+)",
        "N_TR": r"N_TR=\s+([0-9.]+)", 
        "N_IT": r"N_IT=\s+([0-9.]+)",
        
        # Structure stats
        "N_I": r"N_I=\s+([0-9]+)",
        "N_L": r"N_L=\s+([0-9]+)",
        "M": r"M=\s+([0-9.]+)",
        "D_MAX": r"D_MAX=\s+([0-9]+)",
        "D_AVG": r"D_AVG=\s+([0-9.]+)",
    }

    for key, pattern in patterns.items():
        match = re.search(pattern, output)
        if match:
            data[key] = float(match.group(1))
            
    # Fallback for SAH (Initial cost for reference)
    if "SAH" not in data:
        match = re.search(r"SAH.Initial=\s+([0-9.]+)", output)
        if match:
            data["SAH"] = float(match.group(1))

    return data

def aggregate_results(results_list):
    """
    Aggregates results: 
    - USES MIN() for Times (T_B, T_R) to ignore system load noise.
    - USES MEAN() for Counts (SAH, Traversals, Intersections).
    """
    aggregated = {}
    
    # Get all keys present across all runs
    all_keys = set().union(*results_list)
    
    for key in all_keys:
        values = [r[key] for r in results_list if key in r]
        if not values: continue
        
        # LOGIC SWITCH: Min for Time, Mean for others
        if key in ["T_B", "T_R"]:
            aggregated[key] = min(values)
        else:
            aggregated[key] = statistics.mean(values)
            
    return aggregated

def print_scene_report(scene, stats_ref, stats_opt):
    """Prints a comparison table for a specific scene."""
    
    print(f"\n{'='*65}")
    print(f" SCENE REPORT: {scene}")
    print(f"{'='*65}")
    
    # Headers
    print(f"{'Metric':<22} | {'Reference':<12} | {'Optimized':<12} | {'Change':<10}")
    print("-" * 65)

    # Metrics to display
    metrics = [
        ("Build Time (s)", "T_B"),
        ("Raytrace Time (s)", "T_R"),
        ("SAH Cost", "SAH"),
        ("Traversals (N_TR)", "N_TR"),
        ("Intersections (N_IT)", "N_IT"),
        ("Inner Nodes (N_I)", "N_I"),
        ("Memory (MB)", "M"),
        ("Max Depth (D_MAX)", "D_MAX"),
        ("Avg Depth (D_AVG)", "D_AVG"),
    ]

    for label, key in metrics:
        val_ref = stats_ref.get(key, 0.0)
        val_opt = stats_opt.get(key, 0.0)
        
        # Calculate improvement
        if val_ref > 0:
            diff_pct = ((val_opt - val_ref) / val_ref) * 100
            diff_str = f"{diff_pct:+.1f}%"
        else:
            diff_str = "N/A"
            
        print(f"{label:<22} | {val_ref:<12.4f} | {val_opt:<12.4f} | {diff_str}")

    print("-" * 65)
    
    # Calculate Performance (Mrays/s) using the MIN time
    nq = stats_ref.get("N_Q", 0)
    tr_ref = stats_ref.get("T_R", 0.0001)
    tr_opt = stats_opt.get("T_R", 0.0001)
    
    perf_ref = (nq / tr_ref) / 1_000_000 if tr_ref > 0 else 0
    perf_opt = (nq / tr_opt) / 1_000_000 if tr_opt > 0 else 0
    
    if perf_ref > 0:
        perf_diff = ((perf_opt - perf_ref) / perf_ref * 100)
        print(f"{'Perf (Mrays/s)':<22} | {perf_ref:<12.3f} | {perf_opt:<12.3f} | {perf_diff:+.1f}%")
    else:
         print(f"{'Perf (Mrays/s)':<22} | {perf_ref:<12.3f} | {perf_opt:<12.3f} | N/A")

    print(f"{'='*65}\n")

def main():
    print(f"--- Benchmark Suite Started ---")
    print(f"Iterations: {ITERATIONS} (Taking MINIMUM for times)")
    print(f"Scenes: {SCENES}")
    print("-" * 30)

    for scene in SCENES:
        raw_ref = []
        raw_opt = []
        
        # 1. Run Loop
        for i in range(ITERATIONS):
            print(f"[{scene}] Run {i+1}/{ITERATIONS}...", end="", flush=True)
            
            # Reference
            out_ref = run_simulation(scene, use_optimization=False)
            if out_ref: raw_ref.append(parse_metrics(out_ref))
            
            # Optimized
            out_opt = run_simulation(scene, use_optimization=True)
            if out_opt: 
                raw_opt.append(parse_metrics(out_opt))
                
                # Save Graph Data from the first run only
                if i == 0 and "GRAPH_DATA" in out_opt:
                     with open(f"{scene}_convergence.csv", "w") as f:
                        f.write("Iteration,Cost\n")
                        for line in out_opt.splitlines():
                            if "GRAPH_DATA" in line:
                                parts = line.split()
                                if len(parts) >= 3:
                                    f.write(f"{parts[1]},{parts[2]}\n")
            
            print(" Done.")

        # 2. Aggregate Results (Min for Times, Mean for Counts)
        avg_ref = aggregate_results(raw_ref)
        avg_opt = aggregate_results(raw_opt)
        
        # 3. Print Report
        print_scene_report(scene, avg_ref, avg_opt)

if __name__ == "__main__":
    main()