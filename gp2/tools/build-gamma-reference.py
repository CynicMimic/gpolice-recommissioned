"""Build the RGB6 test oracle using the GP1 catalog generator."""
from pathlib import Path
import sys

sys.path.insert(0, str(Path(__file__).resolve().parents[2] / "gp1/scripts"))
from catalog_bloom_gamma import gamma_table

rows = []
for level in range(6, 21):
    table = gamma_table(level)
    rows.append("{" + ",".join(str(table[i * 4] >> 10) for i in range(64)) + "}")
Path(sys.argv[1]).write_text("static constexpr unsigned char gp1_gamma_reference[15][64]={\n"
                             + ",\n".join(rows) + "\n};\n")
