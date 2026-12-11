#!/usr/bin/env python3
"""Telecharge le catalogue HYG (v3) et extrait les etoiles brillantes.

A lancer UNE FOIS sur une machine connectee a Internet, puis transferer le
fichier CSV genere sur la machine air-gapped:

    python3 fetch_hyg.py [mag_max] [sortie.csv]

Defauts: mag_max=5.5, sortie=data/stars_hyg.csv
Source: https://github.com/astronexus/HYG-Database (licence CC BY-SA 4.0)
"""
import csv
import sys
import urllib.request

URL = "https://raw.githubusercontent.com/astronexus/HYG-Database/main/hyg/CURRENT/hygdata_v41.csv"


def main() -> None:
    mag_max = float(sys.argv[1]) if len(sys.argv) > 1 else 5.5
    out_path = sys.argv[2] if len(sys.argv) > 2 else "data/stars_hyg.csv"

    print(f"telechargement de {URL} ...")
    with urllib.request.urlopen(URL) as resp:
        lines = resp.read().decode("utf-8").splitlines()

    reader = csv.DictReader(lines)
    kept = 0
    with open(out_path, "w", newline="", encoding="utf-8") as out:
        out.write("name,ra_deg,dec_deg,mag\n")
        for row in reader:
            try:
                mag = float(row["mag"])
            except (ValueError, KeyError):
                continue
            if mag > mag_max:
                continue
            ra = float(row["ra"])
            dec = float(row["dec"])
            name = row.get("proper") or f"HYG{row.get('id', '')}"
            name = name.replace(",", " ").strip() or f"HYG{row.get('id', '')}"
            out.write(f"{name},{ra:.6f},{dec:.6f},{mag:.3f}\n")
            kept += 1
    print(f"{kept} etoiles ecrites dans {out_path}")


if __name__ == "__main__":
    main()
