"""Tests du backend (bibliothèque standard uniquement).

    cd app/backend && ./venv/bin/python -m unittest discover -s tests

L'application tourne dans un dossier temporaire, avec un faux lot M03 écrit en
Python : son algorithme `echo` note les arguments reçus dans `args.json`.
"""

import io
import json
import sys
import tempfile
import unittest
from pathlib import Path

sys.path.insert(0, str(Path(__file__).resolve().parents[1]))

from app import create_app  # noqa: E402
from config import Config  # noqa: E402

FAKE_BINARY = f'''#!/usr/bin/env python3
import json, pathlib, sys
algo, args = sys.argv[1], sys.argv[2:]
source = args[args.index("--in") + 1]
out = pathlib.Path(args[args.index("--out") + 1])
params = [args[i + 1] for i, a in enumerate(args) if a == "--param"]
data = pathlib.Path(source).read_bytes()
if algo == "fail":
    print(json.dumps({{"status": "error", "code": 3, "message": "dimensions incohérentes"}}))
    sys.exit(3)
name = "result.ppm" if data[:2] in (b"P6", b"P3") else "result.pgm"
(out / name).write_bytes(data)
heads = {{p: pathlib.Path(p).read_bytes()[:2].decode()
         for kv in params for p in kv.split("=", 1)[1].split(",") if p.startswith("/")}}
(out / "args.json").write_text(json.dumps(
    {{"in": source, "in_magic": data[:2].decode(), "params": params, "magics": heads}}))
print(json.dumps({{"status": "ok", "outputs": [name, "args.json"], "ms": 1.0}}))
'''


def algorithm(algo_id, *params, **extra):
    return {"id": algo_id, "label": algo_id.title(), "input": "any", "params": list(params),
            "outputs": [{"file": "result.pgm", "type": "gray", "label": "Image résultat"}],
            **extra}


REF = {"name": "ref", "label": "Seconde image", "type": "image"}
REFS = {"name": "refs", "label": "Images", "type": "image_list"}
RATIO = {"name": "ratio", "label": "Ratio", "type": "float", "default": 1.5, "min": 0, "max": 8}


def pnm(width, height, pixels, channels=1):
    magic = "P5" if channels == 1 else "P6"
    return f"{magic}\n{width} {height}\n255\n".encode() + bytes(pixels)


class AppTest(unittest.TestCase):
    def setUp(self):
        folder = tempfile.TemporaryDirectory()
        self.addCleanup(folder.cleanup)
        root = Path(folder.name)
        saved = {key: getattr(Config, key) for key in vars(Config) if key.isupper()}
        self.addCleanup(lambda: [setattr(Config, k, v) for k, v in saved.items()])
        Config.BASE_DIR = root
        Config.ALGOS_DIR = root / "algos"
        Config.SHARED_IMAGES_DIR = root / "shared" / "images"
        Config.REGISTRY_PATH = root / "registry.json"
        for key in ("UPLOAD_DIR", "WORKDIR", "RESULTS_DIR", "DATABASE_DIR", "LOG_DIR"):
            setattr(Config, key, root / key.lower())
        Config.DATABASE_PATH = Config.DATABASE_DIR / "app.db"

        algorithms = [algorithm("echo", REF), algorithm("many", REFS), algorithm("copy"),
                      algorithm("mul", RATIO), algorithm("fail"),
                      algorithm("only_gray", input="gray")]
        lot = Config.ALGOS_DIR / "m03"
        (lot / "bin").mkdir(parents=True)
        (lot / "tests" / "images").mkdir(parents=True)
        (lot / "tests" / "images" / "demo.pgm").write_bytes(pnm(2, 2, [1, 2, 3, 4]))
        (lot / "manifest.json").write_text(json.dumps(
            {"group": "M03", "binary": "traitimg-m03", "algorithms": algorithms}))
        binary = lot / "bin" / "traitimg-m03"
        binary.write_text(FAKE_BINARY)
        binary.chmod(0o755)
        Config.REGISTRY_PATH.write_text(json.dumps({"schema": 1, "groups": [
            {"id": "M03", "label": "Faux lot", "binary": "traitimg-m03", "available": True,
             "algorithms": algorithms}]}))

        self.app = create_app()
        self.addCleanup(self.app.extensions["traitimg"].db.close)
        self.client = self.app.test_client()

    # ------------------------------------------------------------- raccourcis

    def upload(self, data, name="image.pgm"):
        response = self.client.post("/api/images/upload",
                                    data={"file": (io.BytesIO(data), name)})
        self.assertEqual(response.status_code, 201, response.json)
        return response.json["image"]["id"]

    def execute(self, image, algo, status=200, **params):
        response = self.client.post("/api/execute", json={
            "image_id": image, "algorithm_id": algo, "params": params})
        self.assertEqual(response.status_code, status, response.json)
        return response.json

    @staticmethod
    def received(run):
        """Arguments effectivement reçus par le binaire."""
        return next(o["json"] for o in run["outputs"] if o["filename"] == "args.json")

    # --------------------------------------------------- images en paramètre

    def test_reference_image_is_passed_as_absolute_path(self):
        a = self.upload(pnm(2, 1, [1, 2]), "a.pgm")
        b = self.upload(pnm(2, 1, [3, 4]), "b.pgm")
        run = self.execute(a, "echo", ref=b)
        self.assertEqual(self.received(run)["params"], [f"ref={Config.UPLOAD_DIR / b}.pgm"])
        self.assertEqual(run["algorithm"]["params"]["ref"], "b.pgm")

    def test_image_list_accepts_json_list_or_text(self):
        a, b = self.upload(pnm(1, 1, [1])), self.upload(pnm(1, 1, [2]))
        want = [f"refs={Config.UPLOAD_DIR / a}.pgm,{Config.UPLOAD_DIR / b}.pgm"]
        for value in ([a, b], f"{a},{b}"):
            self.assertEqual(self.received(self.execute(a, "many", refs=value))["params"], want)

    def test_missing_or_unknown_reference_is_refused(self):
        a = self.upload(pnm(1, 1, [1]))
        self.assertIn("choisissez une image", self.execute(a, "echo", 400)["details"][0])
        for bad in ("img_000000000000", "../../etc/passwd", "a.pgm"):
            self.assertIn("introuvable", self.execute(a, "echo", 400, ref=bad)["details"][0])

    # ------------------------------------------------ compatibilité imgio.c

    def test_images_unreadable_by_reference_imgio_are_sent_as_ascii(self):
        for first in (9, 10, 13, 32, 35):
            image = self.upload(pnm(2, 1, [first, 7]))
            got = self.received(self.execute(image, "many", refs=[image]))
            self.assertEqual(got["in_magic"], "P2")
            # Même copie pour l'entrée et la référence : `average` la reconnaît.
            self.assertEqual(got["params"], [f"refs={got['in']}"])
        image = self.upload(pnm(2, 1, [11, 7]))
        self.assertEqual(self.received(self.execute(image, "copy"))["in_magic"], "P5")

    def test_temporary_copies_are_removed(self):
        self.execute(self.upload(pnm(1, 1, [10])), "copy")
        self.assertEqual([p.name for p in Config.WORKDIR.iterdir() if "_in_" in p.name], [])

    # ------------------------------------------------------ sorties, erreurs

    def test_color_output_keeps_its_manifest_label(self):
        run = self.execute(self.upload(pnm(1, 1, [1, 2, 3], 3), "c.ppm"), "copy")
        output = run["outputs"][0]
        self.assertEqual((output["filename"], output["label"], output["output_type"]),
                         ("result.ppm", "Image résultat", "rgb"))

    def test_float_precision_is_kept(self):
        run = self.execute(self.upload(pnm(1, 1, [1])), "mul", ratio="1.23456789")
        self.assertEqual(self.received(run)["params"], ["ratio=1.23456789"])

    def test_binary_error_reaches_the_client_and_the_history(self):
        answer = self.execute(self.upload(pnm(1, 1, [1])), "fail", 422)
        self.assertEqual(answer["error"], "dimensions incohérentes")
        last = self.client.get("/api/history").json["history"][0]
        self.assertEqual((last["status"], last["error_code"]), ("error", 3))

    def test_incompatible_input_is_refused(self):
        color = self.upload(pnm(1, 1, [1, 2, 3], 3), "c.ppm")
        self.assertEqual(self.execute(color, "only_gray", 400)["code"], "wrong_input_type")

    # ------------------------------------------------------ autres fonctions

    def test_batch_reports_each_image(self):
        gray, color = self.upload(pnm(1, 1, [1])), self.upload(pnm(1, 1, [1, 2, 3], 3), "c.ppm")
        runs = self.client.post("/api/execute/batch", json={
            "image_ids": [gray, color], "algorithm_id": "only_gray"}).json["runs"]
        self.assertEqual([run["status"] for run in runs], ["ok", "error"])

    def test_pipeline_can_reuse_the_first_image(self):
        image = self.upload(pnm(1, 1, [1]))
        steps = [{"algorithm_id": "copy"}, {"algorithm_id": "echo", "params": {"ref": "@input"}}]
        saved = self.client.post("/api/pipelines", json={"name": "p", "steps": steps})
        self.assertEqual(saved.status_code, 201, saved.json)
        answer = self.client.post("/api/pipelines/run", json={"image_id": image, "steps": steps})
        self.assertEqual(answer.status_code, 200, answer.json)
        second = answer.json["steps"][1]
        self.assertEqual(self.received(second)["params"], [f"ref={Config.UPLOAD_DIR / image}.pgm"])
        self.assertEqual(second["params"], {"ref": "image de départ"})

    def test_deleting_a_used_image_keeps_the_history(self):
        image = self.upload(pnm(1, 1, [1]))
        self.execute(image, "copy")
        self.assertEqual(self.client.delete(f"/api/images/{image}").status_code, 200)
        history = self.client.get("/api/history").json["history"]
        self.assertEqual((len(history), history[0]["input_preview_url"]), (1, None))

    def test_samples_are_imported_once(self):
        path = self.client.get("/api/samples").json["samples"][0]["path"]
        self.assertEqual(path, "algos/m03/tests/images/demo.pgm")
        first = self.client.post("/api/samples/import", json={"path": path}).json["image"]
        again = self.client.post("/api/samples/import", json={"path": path}).json["image"]
        self.assertEqual(first, again)
        for bad in ("algos/m03/manifest.json", "../secret.pgm", None):
            answer = self.client.post("/api/samples/import", json={"path": bad})
            self.assertEqual(answer.status_code, 404)

    def test_lots_state(self):
        lots = {lot["id"]: lot for lot in self.client.get("/api/lots").json["lots"]}
        self.assertEqual(len(lots), 12)
        self.assertEqual((lots["M03"]["state"], lots["M04"]["state"]), ("ready", "absent"))
        (Config.ALGOS_DIR / "m03" / "bin" / "traitimg-m03").unlink()
        self.assertEqual(self.client.post("/api/lots/m03/tests").json["code"],
                         "binary_unavailable")
        self.assertEqual(self.client.post("/api/lots/m04/build").json["code"], "lot_absent")
        self.assertEqual(self.client.post("/api/lots/m03/rm").status_code, 404)

    def test_foreign_web_pages_cannot_act(self):
        for origin, status in (("https://exemple.org", 403), ("http://localhost:3000", 404)):
            answer = self.client.post("/api/lots/m99/build", headers={"Origin": origin})
            self.assertEqual(answer.status_code, status)

    def test_zip_contains_the_outputs(self):
        run = self.execute(self.upload(pnm(1, 1, [1])), "copy")
        answer = self.client.get(f"/api/results/{run['execution_id']}/download.zip")
        self.assertEqual(answer.mimetype, "application/zip")
        self.assertTrue(answer.data.startswith(b"PK"))


if __name__ == "__main__":
    unittest.main()
