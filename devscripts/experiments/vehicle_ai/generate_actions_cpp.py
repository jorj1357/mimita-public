import json
from pathlib import Path
root = Path(__file__).resolve().parents[3]
rows = json.loads((root / "devscripts/experiments/vehicle_ai/action-table.json").read_text())["rows"]
text = '#include "ai/whiskers-actions.h"\nconst float kWhiskersActions[90][8] = {\n'
for row in rows:
    text += "    {" + ", ".join(str(float(v)) for v in row) + "},\n"
text += '};\n'
text += '''WhiskersControls decodeWhiskersAction(int index) {
    if (index < 0 || index >= 90) index = 0;
    const float* r = kWhiskersActions[index];
    return {r[0], r[1], r[2], r[3], r[4], r[5] > 0.5f, r[6] > 0.5f, r[7] > 0.5f, index};
}
int argmaxWhiskersLogits(const float* logits, int count) {
    if (!logits || count <= 0) return 0;
    int best = 0;
    for (int i = 1; i < count && i < 90; ++i)
        if (logits[i] > logits[best]) best = i;
    return best;
}
'''
(root / "src/ai/whiskers-actions.cpp").write_text(text, encoding="utf-8")
