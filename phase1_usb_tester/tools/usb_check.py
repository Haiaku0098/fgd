"""Make the offline phone checker for the exact USB build being distributed."""
import hashlib
import json
import sys
from pathlib import Path
from zlib import crc32

# Previously distributed CI bytes. Other builds may differ at the same version.
records = [
    ["KMUSB0001-v1.26.pkg", 229184, "1fe1852a", "b971cc05df086b2c7db5956b4cbd07c52981bca8cb6b7ff7315010ae6ff2b712"],
    ["KMUSB0001-v1.27.pkg", 246640, "4c8c5965", "8d00a5abdff5a4d70a40488ed662ecbf2b3387978aec327f2454e4cfb0a44763"],
    ["KMUSB0001-v1.29.pkg", 253664, "90f5557a", "9ca098ee08c1c552c3aad91f71be16b63c3643f809e331fb1e82933a424f253c"],
    ["KMUSB0001-v1.30.pkg", 257168, "5b0c80c2", "d00b348dc4a9e89a513b9179ff35e91737005171c158d4fb9a788e74947a94fb"],
    ["KMUSB0001-v1.31.pkg", 263232, "3eb038ee", "202e633b1cd01df088d6043366ae787b2f7131b1e90f7db6da1ba13e2a346149"],
]
module = Path(sys.argv[1])
data = module.read_bytes()
records.append([module.name, len(data), f"{crc32(data):08x}", hashlib.sha256(data).hexdigest()])
page = Path(__file__).with_name("check.template.html").read_text(encoding="utf-8")
module.with_name("Cek-KM.html").write_text(page.replace("/*FILES*/[]", json.dumps(records)), encoding="utf-8")
