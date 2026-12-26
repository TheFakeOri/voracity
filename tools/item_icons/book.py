"""The list of all pictures; every function below @item(...) models one."""
BOOK, _last = {}, []
class Item:
    def __call__(self, id, **look):
        def keep(f): BOOK[id] = dict(make=f, **look); _last[:] = [id]; return f
        return keep
    def pose(self, **k): BOOK[_last[0]].update(k)      # for the item above: tilt, turn and room, see kit.shoot; bright, even, hatch, details and sat, see ink.draw
item = Item()
