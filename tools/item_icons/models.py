"""Downloads the models that some item pictures are drawn from into models/ (or $ICON_MODELS). All of them are CC0: polyhaven.com, and the skull by CDmir from opengameart.org."""
import io, json, os, urllib.request, zipfile
from kit import MODELS
HAVEN = ("wooden_axe_02", "ornate_medieval_dagger", "wooden_handle_saber", "kite_shield", "Lantern_01", "vintage_pocket_watch", "chemistry_set", "vintage_binocular", "magnifying_glass_01")
SKULL = "https://opengameart.org/sites/default/files/skull-obj.zip"
def get(url): return urllib.request.urlopen(urllib.request.Request(url, headers={"User-Agent": "item-icons"}), timeout=90).read()
def put(path, data):
    path = os.path.normpath(os.path.join(MODELS, path)); assert path.startswith(os.path.normpath(MODELS) + os.sep); os.makedirs(os.path.dirname(path), exist_ok=True); open(path, "wb").write(data)
if __name__ == "__main__":
    for name in HAVEN:
        g = json.loads(get("https://api.polyhaven.com/files/" + name))["gltf"]["2k"]["gltf"]; put(name + "/" + os.path.basename(g["url"]), get(g["url"]))
        for path, f in g["include"].items(): put(name + "/" + path, get(f["url"]))
        print(name)
    put("studio_small_09.hdr", get(json.loads(get("https://api.polyhaven.com/files/studio_small_09"))["hdri"]["2k"]["hdr"]["url"]))
    z = zipfile.ZipFile(io.BytesIO(get(SKULL))); [put("skull/" + i.filename, z.read(i)) for i in z.infolist() if not i.is_dir()]
