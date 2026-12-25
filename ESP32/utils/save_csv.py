import serial
import csv

PORT = "COM5"
BAUD = 115200

ser = serial.Serial(PORT, BAUD, timeout=1)

file = open("../datasetCSV/ADLs_sitting.csv", "w", newline="")
writer = csv.writer(file)

writer.writerow([
    "window",
    "sample",
    "ax","ay","az",
    "gx","gy","gz",
    "label"
])

window_id = 0
samples = []
label = 0

print("Logging...")

while True:

    line = ser.readline().decode(errors="ignore").strip()

    if not line:
        continue

    if line == "WINDOW_START":
        samples = []
        continue

    if line.startswith("LABEL:"):
        label = int(line.split(":")[1])
        continue

    if line == "WINDOW_END":

        for i, s in enumerate(samples):
            writer.writerow([
                window_id,
                i,
                s[0], s[1], s[2],
                s[3], s[4], s[5],
                label
            ])

        file.flush()

        print(f"Saved window {window_id}   Label={label}")

        window_id += 1
        continue

    try:
        parts = line.split(",")

        if len(parts) == 6:

            samples.append([
                float(parts[0]),
                float(parts[1]),
                float(parts[2]),
                float(parts[3]),
                float(parts[4]),
                float(parts[5])
            ])

    except:
        pass