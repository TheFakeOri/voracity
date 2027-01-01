#include "collide.h"
#include "json_reader.h"
#include "notation.h"
#include "sim.h"
#include <cctype>
namespace vor {
namespace {
using namespace jsonio;

EffectKind kindOf(const Node& n) {
  std::string key;
  for (const char c : n.string())
    if (c != '_') key += char(std::tolower(static_cast<unsigned char>(c)));
  if (key == "meleecone") return EffectKind::MeleeCone;
  if (key == "projectile") return EffectKind::Projectile;
  if (key == "dash") return EffectKind::Dash;
  if (key == "areaburst") return EffectKind::AreaBurst;
  if (key == "lob") return EffectKind::Lob;
  if (key == "swapweapon") return EffectKind::SwapWeapon;
  if (key == "aid") return EffectKind::Aid;
  if (key == "place") return EffectKind::Place;
  if (key == "trigger") return EffectKind::Trigger;
  if (key == "summon") return EffectKind::Summon;
  if (key == "become") return EffectKind::Become;
  if (key == "squares") return EffectKind::Squares;
  if (key == "beam") return EffectKind::Beam;
  if (key == "rays") return EffectKind::Rays;
  if (key == "recall") return EffectKind::Recall;
  if (key == "reap") return EffectKind::Reap;
  if (key == "rift") return EffectKind::Rift;
  if (key == "touch") return EffectKind::Touch;
  if (key == "feed") return EffectKind::Feed;
  if (key == "drag") return EffectKind::Drag;
  if (key == "sprint") return EffectKind::Sprint;
  if (key == "hood") return EffectKind::Hood;
  if (key == "storm") return EffectKind::Storm;
  if (key == "detonate") return EffectKind::Detonate;
  if (key == "refit") return EffectKind::Refit;
  if (key == "slip") return EffectKind::Slip;
  if (key == "hatch") return EffectKind::Hatch;
  if (key == "post") return EffectKind::Post;
  if (key == "frenzy") return EffectKind::Frenzy;
  if (key == "window") return EffectKind::Window;
  if (key == "split") return EffectKind::Split;
  if (key == "borrow") return EffectKind::Borrow;
  if (key == "rehearse") return EffectKind::Rehearse;
  if (key == "still") return EffectKind::Still;
  if (key == "script") return EffectKind::Script;
  if (key == "mask") return EffectKind::Mask;
  if (key == "swing") return EffectKind::Swing;
  if (key == "hurl") return EffectKind::Hurl;
  if (key == "moor") return EffectKind::Moor;
  if (key == "counter") return EffectKind::Counter;
  if (key == "ride") return EffectKind::Ride;
  if (key == "toll") return EffectKind::Toll;
  n.fail("is \"" + n.string() + "\", which is no effect kind; use melee_cone, projectile, dash, area_burst, lob, swap_weapon, aid, place, trigger, summon, become, squares, beam, rays, recall, reap, rift, touch, feed, drag or sprint");
}

DamageType readType(const Node& n) {
  if (n.string() != "physical" && n.string() != "magical") n.fail("must be \"physical\" or \"magical\"");
  return n.string() == "physical" ? DamageType::Physical : DamageType::Magical;
}

std::vector<Apply> readApply(const Node& n) {
  std::vector<Apply> all;
  each(n, "apply", [&](const Node& a) {
    a.object().known({"what", "stacks", "time", "power", "chance", "self"});
    Apply one;
    one.what = a.at("what").string();
    if (a.has("stacks")) one.stacks = int(a.at("stacks").number(1, 99));
    a.get("time", one.time, .05f, 600);
    a.get("power", one.power, .001f, 10000);
    a.get("chance", one.chance, .001f, 1);
    a.get("self", one.self);
    all.push_back(std::move(one));
  });
  return all;
}

Force readForce(const Node& n) {
  static constexpr std::pair<const char*, Force> kNames[] = {{"none", Force::None}, {"blade", Force::Blade}, {"bullet", Force::Bullet}, {"blunt", Force::Blunt}, {"blast", Force::Blast}, {"fire", Force::Fire}, {"magic", Force::Magic}};
  for (const auto& [name, f] : kNames) if (n.string() == name) return f;
  n.fail("is no force; use none, blade, bullet, blunt, blast, fire or magic");
}
Effect readEffect(const Node& n, float castTime, DamageType type) {
  n.object().known({"kind", "at", "damage", "type", "knockback", "stun", "slow", "slowTime", "range", "radius", "halfAngle", "speed", "duration",
                    "pierce", "invulnerable", "hitOnPass", "fx", "spread", "moveSpread", "fuse", "blind", "burn", "burnDamage", "shots", "model",
                    "count", "fan", "bleed", "bleedTime", "apply", "execute", "toAim", "echo", "purge",
                    "angle", "splash", "heal", "healUpTo", "shield", "shieldTime", "haste", "hasteTime", "hear", "light", "boost", "boostTime", "supply", "material",
                    "what", "amount", "anywhere", "lasts", "tribute", "over", "cards", "pack", "wounded",
                    "lines", "reach", "size", "step", "open", "once", "apart", "bounces", "cleanse", "mate", "tempo",
                    "guard", "guardReach", "guardAngle", "web", "wielded", "heavy", "turn", "head", "drop", "loads", "bore", "boreLeft",
                    "blade", "answer", "bats", "brittle", "ring", "carry", "slam", "slamStun", "through", "gather", "trade", "warped", "seek", "there", "spends", "force", "wreck", "returns", "vanish", "madness"});
  Effect e;
  e.kind = kindOf(n.at("kind"));
  n.get("at", e.at, 0, 10);
  n.get("damage", e.damage, 0, 10000);
  if (n.has("force")) e.force = readForce(n.at("force"));
  n.get("wreck", e.wreck, 0, 20);
  e.type = n.has("type") ? readType(n.at("type")) : type;
  n.get("knockback", e.knockback, -24, 24);              // below zero: pulls
  n.get("stun", e.stun, 0, 10);
  n.get("slow", e.slow, 0, .95f);
  n.get("slowTime", e.slowTime, 0, 30);
  if ((e.slow > 0) != (e.slowTime > 0)) n.at(e.slow > 0 ? "slow" : "slowTime").fail("needs both slow and slowTime above zero");
  n.get("range", e.range, 0, 100);
  n.get("radius", e.radius, 0, 50);
  n.get("halfAngle", e.halfAngle, 0, 180, kDeg);
  n.get("speed", e.speed, 0, 200);
  n.get("duration", e.duration, 0, 20);
  n.get("pierce", e.pierce);
  n.get("invulnerable", e.invulnerable);
  n.get("hitOnPass", e.hitOnPass);
  n.get("fx", e.fx);
  n.get("spread", e.spread, 0, 45, kDeg);
  n.get("moveSpread", e.moveSpread, 0, 45, kDeg);
  n.get("fuse", e.fuse, 0, 10);
  n.get("blind", e.blind, 0, 10);
  n.get("burn", e.burn, 0, 30);
  n.get("burnDamage", e.burnDamage, 0, 1000);
  if (n.has("shots")) e.shots = int(n.at("shots").number(0, 99));
  n.get("model", e.model);
  if (n.has("count")) e.count = int(n.at("count").number(1, 24));
  n.get("fan", e.fan, 0, 360, kDeg);
  n.get("bleed", e.bleed, 0, 1000);
  n.get("bleedTime", e.bleedTime, 0, 30);
  if ((e.bleed > 0) != (e.bleedTime > 0)) n.at(e.bleed > 0 ? "bleed" : "bleedTime").fail("needs both bleed and bleedTime above zero");
  n.get("execute", e.execute, 0, 1);
  n.get("toAim", e.toAim);
  n.get("echo", e.echo, 0, 5);
  n.get("purge", e.purge, 0, 1);
  n.get("angle", e.angle, -180, 180, kDeg);
  n.get("splash", e.splash, 0, 20);
  n.get("heal", e.heal, 0, 10000);
  n.get("healUpTo", e.healUpTo, .01f, 1);
  n.get("shield", e.shield, 0, 10000);
  n.get("shieldTime", e.shieldTime, .1f, 600);
  n.get("haste", e.haste, 0, 3);
  n.get("hasteTime", e.hasteTime, 0, 600);
  if ((e.haste > 0) != (e.hasteTime > 0)) n.at(e.haste > 0 ? "haste" : "hasteTime").fail("needs both haste and hasteTime above zero");
  n.get("hear", e.hear, 0, 600);
  if (n.has("light")) e.light = int(n.at("light").number(0, 99));
  e.apply = readApply(n);
  n.get("boost", e.boost, 0, 10);
  n.get("boostTime", e.boostTime, 0, 600);
  if ((e.boost > 0) != (e.boostTime > 0)) n.at(e.boost > 0 ? "boost" : "boostTime").fail("needs both boost and boostTime above zero");
  if (n.has("supply")) e.supply = int(n.at("supply").number(0, 99));
  if (n.has("material")) e.material = int(n.at("material").number(0, 2));
  n.get("what", e.what);
  if (n.has("amount")) e.amount = int(n.at("amount").number(1, 99));
  n.get("anywhere", e.anywhere);
  if (e.anywhere && e.kind != EffectKind::Place) n.at("anywhere").fail("only works for place");
  n.get("lasts", e.lasts, 0, 600);
  n.get("tribute", e.tribute);
  n.get("over", e.over);
  if (e.over && e.kind != EffectKind::Dash) n.at("over").fail("only works for a dash");
  if (n.has("cards")) e.cards = int(n.at("cards").number(0, 9));
  n.get("pack", e.pack);
  n.get("wounded", e.wounded, 0, 10);
  if (n.has("lines")) { e.lines = int(n.at("lines").number(e.kind == EffectKind::Rays ? 1 : 4, 8)); if (e.kind != EffectKind::Rays && e.lines != 4 && e.lines != 8) n.at("lines").fail("must be 4 (the diagonals) or 8 (all of them)"); }
  if (n.has("reach")) e.reach = int(n.at("reach").number(1, Board::kReach));
  n.get("size", e.size, .2f, 10);
  n.get("step", e.step, 0, 5);
  n.get("open", e.open, .05f, 60);
  n.get("once", e.once);
  n.get("apart", e.apart, 0, 10);
  if (n.has("bounces")) e.bounces = int(n.at("bounces").number(0, 20));
  if ((e.apart > 0 || e.bounces > 0) && e.kind != EffectKind::Projectile) n.at(e.apart > 0 ? "apart" : "bounces").fail("only works for a projectile");
  n.get("cleanse", e.cleanse);
  n.get("mate", e.mate, 0, 1);
  n.get("tempo", e.tempo, 0, 60);
  if (e.toAim && e.kind != EffectKind::Dash && e.kind != EffectKind::Projectile) n.at("toAim").fail("only works for a dash or a projectile");
  if (e.echo > 0 && e.kind != EffectKind::Dash) n.at("echo").fail("only works for a dash");
  n.get("guard", e.guard, 0, 60);
  n.get("guardReach", e.guardReach, .2f, 10);
  n.get("guardAngle", e.guardAngle, 1, 180, kDeg);
  n.get("web", e.web);
  if (e.web && (e.kind != EffectKind::Dash || !e.toAim || e.over)) n.at("web").fail("only works for a dash with toAim and without over");
  n.get("wielded", e.wielded);
  if (e.wielded && (e.kind != EffectKind::Projectile || e.count > 1)) n.at("wielded").fail("only works for a single projectile");
  n.get("heavy", e.heavy);
  n.get("turn", e.turn, 0, 3600, kDeg);
  if (e.wielded && e.turn <= 0) n.at("turn").fail("must be above zero for a weapon that is thrown, or it never comes round");
  n.get("head", e.head, 1, 10);
  if (e.head > 0 && e.kind != EffectKind::Projectile) n.at("head").fail("only works for a projectile");
  if (n.has("drop")) {
    const Node d = n.at("drop");
    if (e.kind != EffectKind::Projectile || e.splash > 0) d.fail("only works for a projectile without splash");
    d.object().known({"from", "to", "least"});
    e.drop.from = d.at("from").number(0, 200), e.drop.to = d.at("to").number(.1f, 200), e.drop.least = d.at("least").number(0, 1);
    if (e.drop.to <= e.drop.from) d.at("to").fail("must be farther than from");
    if (!n.has("range")) e.range = kEndless;
  }
  if (n.has("loads")) e.loads = int(n.at("loads").number(0, 2));
  n.get("bore", e.bore, 0, 60);
  n.get("boreLeft", e.boreLeft, 0, 1);
  if (n.has("blade")) {
    const std::string to = n.at("blade").string();
    if (to != "in" && to != "out") n.at("blade").fail("must be \"in\" or \"out\"");
    e.blade = to == "in" ? 1 : 2;
  }
  n.get("answer", e.answer, 0, 5);
  n.get("bats", e.bats);
  if (e.bats && e.kind != EffectKind::MeleeCone) n.at("bats").fail("only works for a melee_cone");
  n.get("brittle", e.brittle);
  n.get("ring", e.ring, 0, 20);
  if (e.ring > 0 && e.kind != EffectKind::Place) n.at("ring").fail("only works for place");
  n.get("carry", e.carry);
  n.get("slam", e.slam, 0, 10000);
  n.get("slamStun", e.slamStun, 0, 10);
  if ((e.carry || e.slam > 0 || e.slamStun > 0) && (e.kind != EffectKind::Dash || !e.hitOnPass || !e.carry || e.over || e.web)) n.at(e.carry ? "carry" : "slam").fail("only works for a dash along the ground with hitOnPass and carry");
  n.get("through", e.through);
  n.get("gather", e.gather, 0, 20);
  n.get("trade", e.trade);
  n.get("warped", e.warped, 0, 10);
  n.get("seek", e.seek, 0, 1440, kDeg);
  n.get("there", e.there);
  n.get("spends", e.spends);
  if (e.spends && e.kind != EffectKind::AreaBurst) n.at("spends").fail("only works for an area_burst");
  for (const char* key : {"through", "gather", "trade", "warped", "seek", "there"}) if (n.has(key) && e.kind != EffectKind::Projectile) n.at(key).fail("only works for a projectile");
  n.get("returns", e.returns), n.get("vanish", e.vanish), n.get("madness", e.madness, 0, 1);
  if (e.returns && (e.kind != EffectKind::Projectile || e.wielded || e.through || e.trade || e.bounces > 0 || e.splash > 0 || e.gather > 0)) n.at("returns").fail("only works for a projectile without wielded, through, trade, bounces, splash or gather");
  if (e.vanish && e.kind != EffectKind::Dash) n.at("vanish").fail("only works for a dash");
  if (e.wielded && (e.through || e.gather > 0 || e.trade)) n.at("wielded").fail("doesn't go with through, gather or trade");
  if (e.trade && (e.pierce || e.through || e.gather > 0)) n.at("trade").fail("needs a shot that ends at whatever it hits, so it doesn't go with pierce, through or gather");
  if (e.echo > 0 && !e.hitOnPass) n.at("echo").fail("needs hitOnPass");
  const auto need = [&](const char* key, float v) { if (!(v > 0)) n.at(key).fail("must be above zero for this kind of effect"); };
  switch (e.kind) {
    case EffectKind::MeleeCone: need("range", e.range); need("halfAngle", e.halfAngle); break;
    case EffectKind::Projectile: need("speed", e.speed); need("range", e.range); need("radius", e.radius); break;
    case EffectKind::Dash: need("range", e.range); need("duration", e.duration); break;
    case EffectKind::AreaBurst: need("radius", e.radius); break;
    case EffectKind::Lob: need("range", e.range); need("speed", e.speed); need("radius", e.radius); if (e.burn > 0) need("burnDamage", e.burnDamage); break;
    case EffectKind::Beam: need("range", e.range); need("radius", e.radius); need("duration", e.duration); break;
    case EffectKind::Rays: need("range", e.range); need("radius", e.radius); break;
    case EffectKind::Touch: need("damage", e.damage); break;
    case EffectKind::Feed: need("range", e.range); break;
    case EffectKind::Drag: need("range", e.range); need("speed", e.speed); need("duration", e.duration); break;
    case EffectKind::Sprint: need("speed", e.speed); break;
    case EffectKind::Hood: need("duration", e.duration); break;
    case EffectKind::Storm: need("range", e.range); need("speed", e.speed); need("duration", e.duration); need("damage", e.damage); break;
    case EffectKind::Recall: need("speed", e.speed); need("radius", e.radius); break;
    case EffectKind::Place: case EffectKind::Trigger: case EffectKind::Summon: case EffectKind::Become: case EffectKind::Reap: n.at("what").string(); break;
    case EffectKind::SwapWeapon: case EffectKind::Aid: case EffectKind::Squares: case EffectKind::Rift: case EffectKind::Refit: case EffectKind::Slip: case EffectKind::Hatch: break;
    case EffectKind::Window: need("range", e.range); break;
    case EffectKind::Split: case EffectKind::Borrow: case EffectKind::Rehearse: need("duration", e.duration); break;
    case EffectKind::Still: need("radius", e.radius); need("duration", e.duration); break;
    case EffectKind::Post: case EffectKind::Frenzy: need("duration", e.duration); break;
    case EffectKind::Detonate: need("radius", e.radius); break;
    case EffectKind::Script: need("range", e.range); need("duration", e.duration); break;
    case EffectKind::Mask: need("halfAngle", e.halfAngle); need("duration", e.duration); need("madness", e.madness); break;
    case EffectKind::Swing: need("damage", e.damage); break;
    case EffectKind::Hurl: need("damage", e.damage); need("speed", e.speed); break;
    case EffectKind::Moor: need("range", e.range); need("speed", e.speed); need("duration", e.duration); need("radius", e.radius); break;
    case EffectKind::Counter: if (!n.has("range")) e.range = kEndless; else need("range", e.range); break;
    case EffectKind::Ride: need("speed", e.speed); break;
    case EffectKind::Toll: need("duration", e.duration); break;
  }
  const bool lasts = e.kind == EffectKind::Hood || e.kind == EffectKind::Storm || e.kind == EffectKind::Post || e.kind == EffectKind::Frenzy || e.kind == EffectKind::Split || e.kind == EffectKind::Borrow || e.kind == EffectKind::Rehearse || e.kind == EffectKind::Still || e.kind == EffectKind::Script || e.kind == EffectKind::Mask || e.kind == EffectKind::Moor || e.kind == EffectKind::Toll;       // whatever its fighter does next
  if (e.at + (lasts ? 0.f : e.duration) > castTime + 1e-4f)
    n.fail("ends after the castTime of its ability (" + Node::text(castTime) + " s); effects must fit inside it");
  return e;
}

// Notes are written as [beat, key 1 to 3, tone] or [beat, key, tone, beats it is held].
thread_local std::string folder;                 // of the file that is being read

void readSong(const Node& n, SongDef& s, const CharacterDef& c, DamageType type) {
  n.object().known({"lead", "pieces", "notes", "keys", "sustain", "finale", "flawless", "spread"});
  const auto read = [&](const Node& list, std::vector<Effect>& to) {
    for (size_t i = 0; i < list.array(); ++i) to.push_back(readEffect(list.at(i), 0, type));
  };
  if (!c.music.exists()) n.fail("needs a character with \"music\"");
  s.lead = int(n.at("lead").number(1, 16));
  n.get("flawless", s.flawless, 0, 1);
  n.get("spread", s.spread, 0, 10);
  s.notes = n.at("notes").number(1, 1000);
  const Node keys = n.at("keys");
  if (keys.array() != 3) keys.fail("must hold a list of effects for each of the three keys");
  for (size_t i = 0; i < 3; ++i) read(keys.at(i), s.keys[i]);
  if (n.has("sustain")) read(n.at("sustain"), s.sustain);
  if (n.has("finale")) read(n.at("finale"), s.finale);
  s.pieces = readPieces(folder + n.at("pieces").string(), c.music, s.notes, s.files);
  if (s.pieces.empty() || s.pieces.size() > SongDef::kPieces) n.at("pieces").fail("must be a folder with between one and " + std::to_string(SongDef::kPieces) + " songs");
}

AbilityDef readAbility(const Node& n, const CharacterDef& c, DamageType type) {
  n.object().known({"id", "name", "clip", "fx", "cooldown", "castTime", "recover", "moveScale", "lunge", "effects", "track", "warmup", "hop", "icon", "raged", "needsRage", "shells", "reload", "heat", "perShot",
                    "onRelease", "charges", "needs", "early", "from", "found", "about", "again", "last", "wields", "rest", "charge", "sights", "missed", "near", "sharp", "song", "forward", "inLeap", "ammo", "struck"});
  AbilityDef a;
  a.id = n.at("id").string();
  a.name = n.at("name").string();
  a.clip = n.at("clip").string();
  bool found = false;
  for (const auto& [role, clip] : c.clips) found |= role == a.clip;
  if (!found) n.at("clip").fail("names the role \"" + a.clip + "\", which is not listed in \"clips\"");
  n.get("fx", a.fx);
  a.cooldown = n.at("cooldown").number(.05f, 600);
  a.castTime = n.at("castTime").number(0, 10);
  n.get("recover", a.recover, 0, 10);
  n.get("moveScale", a.moveScale, 0, 2);
  n.get("lunge", a.lunge, 0, 5);
  n.get("track", a.track);
  n.get("inLeap", a.inLeap);
  n.get("warmup", a.warmup, 0, 600);
  n.get("icon", a.icon);
  n.get("about", a.about);
  if (n.has("hop")) {
    const Node h = n.at("hop").object();
    h.known({"window", "gain", "max", "clip", "land"});
    a.hop.window = h.at("window").number(.02f, 1);
    a.hop.gain = h.at("gain").number(0, 2);
    a.hop.max = int(h.at("max").number(1, 50));
    h.get("clip", a.hop.clip);
    h.get("land", a.hop.land);
    if (a.recover < a.hop.window) h.at("window").fail("must not be longer than the recover time of the ability");
  }
  if (n.has("shells")) {
    a.shells = int(n.at("shells").number(1, 99));
    a.reload = n.at("reload").number(.1f, 10);
    n.get("perShot", a.perShot);
  }
  if (n.has("heat")) {
    const Node h = n.at("heat");
    h.object().known({"burst", "rest", "cool", "seize"});
    a.heat.burst = h.at("burst").number(.5f, 60);
    h.get("rest", a.heat.rest, 0, 10), h.get("cool", a.heat.cool, .1f, 60), h.get("seize", a.heat.seize, .1f, 60);
    if (a.shells > 0) n.at("heat").fail("doesn't go with \"shells\"");
  }
  n.get("needsRage", a.needsRage);
  n.get("onRelease", a.onRelease);
  n.get("forward", a.forward);
  if (a.forward && !c.flat) n.at("forward").fail("needs a character that is \"flat\"");
  each(n, "needs", [&](const Node& one) { a.needs.push_back(one.string()); });
  each(n, "early", [&](const Node& one) { a.early.push_back(one.string()); });
  if (n.has("from")) {
    const std::string from = n.at("from").string();
    if (from != "to_card" && from != "off_card" && from != "again" && from != "away" && from != "sheathed" && from != "answer" && from != "fitted") n.at("from").fail("must be \"to_card\", \"off_card\", \"again\", \"away\", \"sheathed\", \"answer\" or \"fitted\"");
    if (from == "fitted" && !c.hangar.exists()) n.at("from").fail("needs a character with \"hangar\"");
    if (from == "sheathed" && !c.sheath.exists()) n.at("from").fail("needs a character with \"sheath\"");
    if ((from == "to_card" || from == "off_card") && !c.grow.exists()) n.at("from").fail("needs a character with \"grow\"");
    a.from = from == "to_card" ? AbilityDef::From::ToCard : from == "off_card" ? AbilityDef::From::OffCard : from == "away" ? AbilityDef::From::Away : from == "sheathed" ? AbilityDef::From::Sheathed : from == "answer" ? AbilityDef::From::Answer : from == "fitted" ? AbilityDef::From::Fitted : AbilityDef::From::Again;
  }
  if (n.has("found")) a.found = int(n.at("found").number(1, 99));
  if (n.has("charges")) a.charges = int(n.at("charges").number(1, 20));
  n.get("ammo", a.ammo);
  if (a.ammo && a.charges < 2) n.at("ammo").fail("needs \"charges\"");
  const auto read = [&](const Node& list, std::vector<Effect>& to) {
    if (list.array() == 0) list.fail("must hold at least one effect");
    for (size_t i = 0; i < list.j->size(); ++i) to.push_back(readEffect(list.at(i), a.castTime, type));
  };
  read(n.at("effects"), a.effects);
  if (n.has("raged")) read(n.at("raged"), a.raged);
  if (n.has("last")) read(n.at("last"), a.last);
  if (!a.last.empty() && a.shells <= 0) n.at("last").fail("needs \"shells\"");
  if (n.has("perShot") && (a.shells <= 0 || !a.last.empty())) n.at("perShot").fail("needs \"shells\" and doesn't go with \"last\"");
  n.get("again", a.again, 0, 60);
  n.get("wields", a.wields);
  n.get("struck", a.struck, .05f, 1);
  if (a.struck < 1 && (a.charges > 1 || a.cooldown <= 0)) n.at("struck").fail("needs a \"cooldown\" and doesn't go with \"charges\"");
  n.get("rest", a.rest, 0, 600);
  if (n.has("missed")) {
    a.missed = n.at("missed").number(0, 60);
    if (a.rest > 0) n.at("missed").fail("can't be combined with rest");
    if (std::none_of(a.effects.begin(), a.effects.end(), [](const Effect& e) { return e.kind == EffectKind::MeleeCone; })) n.at("missed").fail("needs a melee_cone");
  }
  if (n.has("charge")) {
    const Node h = n.at("charge").object();
    h.known({"full", "most", "weak", "move", "peak"});
    a.charge.full = h.at("full").number(.1f, 10);
    a.charge.most = h.at("most").number(a.charge.full, 30);
    h.get("weak", a.charge.weak, 0, 1);
    h.get("move", a.charge.move, 0, 2);
    if (h.has("peak")) read(h.at("peak"), a.charge.peak);
    if (a.onRelease || a.charges > 1) n.at("charge").fail("can't be combined with onRelease or charges");
  }
  if ((n.has("sharp") || n.has("near") || n.has("song")) && !c.music.exists()) n.at(n.has("song") ? "song" : n.has("sharp") ? "sharp" : "near").fail("needs a character with \"music\"");
  if (n.has("sharp")) read(n.at("sharp"), a.sharp);
  if (n.has("near")) read(n.at("near"), a.near);
  if (a.sharp.empty() != a.near.empty()) n.at(a.near.empty() ? "sharp" : "near").fail("needs both sharp and near");
  if (n.has("song")) readSong(n.at("song"), a.song, c, type);
  if (n.has("sights")) {
    const Node h = n.at("sights").object();
    h.known({"zoom", "time", "steady", "move", "scope"});
    if (!c.eyes.exists()) n.at("sights").fail("needs a character with \"eyes\"");
    a.sights.zoom = h.at("zoom").number(1.05f, 12);
    h.get("time", a.sights.time, .02f, 2);
    h.get("steady", a.sights.steady, 0, 1);
    h.get("move", a.sights.move, .1f, 1);
    h.get("scope", a.sights.scope);
  }
  if (!c.rage.exists() && (a.needsRage || !a.raged.empty())) n.at(a.needsRage ? "needsRage" : "raged").fail("needs a character with \"rage\"");
  return a;
}

// One number for each rarity.
void weights(const Node& n, float (&to)[kRarities], float lo, float hi) {
  if (n.array() != size_t(kRarities)) n.fail("must hold four numbers: common, rare, epic, mythic");
  float all = 0;
  for (size_t i = 0; i < size_t(kRarities); ++i) all += to[i] = n.at(i).number(lo, hi);
  if (all <= 0) n.fail("must not be all zero");
}

// What it is made of and how much it stands, which belong together.
void readStuff(const Node& n, Stuff& stuff, float& health, bool leans = false) {      // leans: it falls with something else
  if (leans ? n.has("health") : n.has("stuff") != n.has("health")) n.fail(leans ? "has no \"health\" of its own as long as it is \"on\" a wall" : "needs both \"stuff\" and \"health\", or neither");
  if (!n.has("stuff")) return;
  const std::string name = n.at("stuff").string();
  for (int i = 1; i < kStuffs; ++i) if (name == nameOf(Stuff(i))) stuff = Stuff(i);
  if (stuff == Stuff::None) n.at("stuff").fail("is no material; use wood, stone, iron or bone");
  if (!leans) n.get("health", health, 1, 10000);
}
Wall readWall(const Node& w) {
  w.object();
  Wall wall;
  wall.center = w.at("center").vec2(-1000, 1000);
  wall.half = w.at("half").vec2(.01f, 1000);
  w.get("angle", wall.angle, -360, 360, kDeg);
  w.get("circle", wall.circle);
  w.get("low", wall.low);
  if (wall.low) wall.height = .8f;
  w.get("height", wall.height, .1f, 100);
  w.get("core", wall.core, .1f, 1);
  readStuff(w, wall.stuff, wall.health);
  constexpr float kPart = 1.8f;                  // metres, about
  if (wall.health > 0 && !wall.circle) wall.parts = std::clamp(int(std::lround(2 * std::max(wall.half.x, wall.half.y) / kPart)), 1, 8);
  return wall;
}

ThingDef readThing(const Node& n, const std::string& id) {
  n.object().known({"name", "radius", "health", "arm", "life", "trigger", "own", "anyone", "fuse", "uses", "rearm", "effects", "group", "limit", "walls", "grid", "half", "area",
                    "haste", "boost", "quick", "slow", "damage", "hides", "smoke", "sight", "piercing", "mirror", "follows", "pickup", "loot", "better", "odds", "lingers", "orders", "pull", "roll", "glare", "portal", "veil", "stage", "robes"});
  ThingDef t;
  t.id = t.name = t.group = id;
  n.get("name", t.name);
  n.get("group", t.group);
  n.get("radius", t.radius, .05f, 10);
  n.get("health", t.health, 0, 100000);
  n.get("arm", t.arm, 0, 60);
  n.get("life", t.life, .1f, 3600);
  n.get("trigger", t.trigger, 0, 50);
  n.get("own", t.own);
  n.get("anyone", t.anyone);
  n.get("fuse", t.fuse, 0, 600);
  if (n.has("uses")) t.uses = int(n.at("uses").number(1, 9999));
  n.get("rearm", t.rearm, 0, 600);
  if (n.has("limit")) t.limit = int(n.at("limit").number(1, 32));
  n.get("grid", t.grid, 0, 20);
  if (n.has("half")) t.half = n.at("half").vec2(0, 50);
  n.get("area", t.area, 0, 50);
  n.get("haste", t.haste, 0, 3);
  n.get("boost", t.boost, 0, 10);
  n.get("quick", t.quick, 0, 50);
  n.get("slow", t.slow, 0, .95f);
  n.get("damage", t.damage, 0, 10000);
  n.get("hides", t.hides);
  n.get("smoke", t.smoke, 0, 50);
  n.get("sight", t.sight, 0, 200);
  n.get("piercing", t.piercing);
  n.get("mirror", t.mirror, 0, 60);
  n.get("follows", t.follows);
  n.get("pull", t.pull, 0, 30);
  if (n.has("glare")) {
    const Node g = n.at("glare").object();
    g.known({"length", "halfAngle", "rate"});
    t.glare.length = g.at("length").number(.5f, 100);
    t.glare.halfAngle = g.at("halfAngle").number(1, 180) * kDeg;
    g.get("rate", t.glare.rate, 0, 60);
  }
  n.get("veil", t.veil, 0, 30), n.get("stage", t.stage), n.get("robes", t.robes);
  if (t.stage && t.area <= 0) n.at("area").fail("must be above zero for a stage");
  n.get("portal", t.portal);
  if (t.portal && (t.half.x <= 0 || t.half.y <= 0 || t.limit != 2)) n.at("portal").fail("needs \"half\" and a \"limit\" of 2");
  if (t.pull > 0 && t.area <= 0) n.at("area").fail("must be above zero for something that pulls");
  n.get("pickup", t.pickup);
  if (n.has("effects")) for (size_t i = 0, count = n.at("effects").array(); i < count; ++i) t.effects.push_back(readEffect(n.at("effects").at(i), 60, DamageType::Magical));
  if (n.has("walls")) for (size_t i = 0, count = n.at("walls").array(); i < count; ++i) t.walls.push_back(readWall(n.at("walls").at(i)));
  if (n.has("loot")) for (size_t i = 0, count = n.at("loot").array(); i < count; ++i) {
    const Node l = n.at("loot").at(i).object();
    l.known({"thing", "at"});
    ThingDef::Loot one;
    const Node what = l.at("thing");
    if (what.j->is_array()) for (size_t j = 0, all = what.array(); j < all; ++j) one.things.push_back(what.at(j).string()); else one.things.push_back(what.string());
    if (one.things.empty()) what.fail("must name at least one thing");
    l.get("at", one.at, 0, 60);
    if (!t.loot.empty() && one.at < t.loot.back().at) l.at("at").fail("must not come before the one above it");
    t.loot.push_back(std::move(one));
  }
  n.get("lingers", t.lingers, 0, 60);
  if (n.has("orders")) {
    const Node o = n.at("orders").object();
    o.known({"range", "speed", "cooldown", "most", "rank", "leaps", "pass"});
    t.orders.range = o.at("range").number(.5f, 100);
    o.get("speed", t.orders.speed, .5f, 200);
    o.get("cooldown", t.orders.cooldown, 0, 600);
    if (o.has("most")) t.orders.most = int(o.at("most").number(0, 99));
    if (o.has("rank")) t.orders.rank = int(o.at("rank").number(0, 9));
    o.get("leaps", t.orders.leaps);
    if (t.arm <= 0) n.at("orders").fail("needs an \"arm\" time above zero");
    each(o, "pass", [&](const Node& e) { t.orders.pass.push_back(readEffect(e, 60, DamageType::Magical)); });
  }
  if (n.has("roll")) {
    t.roll.push_back(readEffect(n.at("roll"), 60, DamageType::Magical));
    if (t.roll[0].kind != EffectKind::Projectile || t.roll[0].count > 1) n.at("roll").fail("must be a single projectile");
  }
  if (n.has("odds")) weights(n.at("odds"), t.odds, 0, 1000);
  if (n.has("better")) for (size_t i = 0, count = std::min(size_t(2), n.at("better").array()); i < count; ++i) t.better[i] = n.at("better").at(i).string();
  if ((t.trigger > 0 || t.fuse > 0) && t.effects.empty() && t.loot.empty() && t.mirror <= 0) n.fail("goes off, so it needs \"effects\"");
  if (t.mirror > 0 && t.area <= 0) n.at("area").fail("must be above zero for a mirror");
  return t;
}

void byType(const Node& n, const char* key, float (&to)[kDamageTypes], float lo, float hi) {
  if (!n.has(key)) return;
  const Node one = n.at(key).object();
  one.known({"physical", "magical"});
  one.get("physical", to[size_t(DamageType::Physical)], lo, hi);
  one.get("magical", to[size_t(DamageType::Magical)], lo, hi);
}

LastingDef readLasting(const Node& n, const std::string& id) {
  n.object().known({"name", "icon", "good", "stacks", "time", "wear", "damage", "slow", "haste", "rate", "boost", "frail", "weak", "stun", "blind", "root", "anchor", "full", "skip", "strike", "gauge"});
  LastingDef k;
  k.id = k.name = id;
  n.get("name", k.name);
  n.get("icon", k.icon);
  n.get("good", k.good);
  if (n.has("stacks")) {
    const Node most = n.at("stacks");
    if (most.j->is_string() && most.string() != "any") most.fail("must be a number or \"any\"");
    k.most = most.j->is_string() ? kNoLimit : int(most.number(1, 100));
  }
  n.get("gauge", k.gauge);
  if (n.has("time") && n.at("time").j->is_string()) {
    if (n.at("time").string() != "any") n.at("time").fail("must be a number or \"any\"");
    k.time = kForever;
  } else n.get("time", k.time, .05f, 600);
  if (n.has("wear")) {
    const std::string wear = n.at("wear").string();
    if (wear != "together" && wear != "one_by_one") n.at("wear").fail("must be \"together\" or \"one_by_one\"");
    if (wear == "one_by_one") k.wear = Wear::OneByOne;
  }
  n.get("damage", k.damage, 0, 10000);
  n.get("slow", k.slow, 0, .95f);
  n.get("haste", k.haste, 0, 3);
  n.get("rate", k.rate, 0, 2);
  n.get("boost", k.boost, 0, 10);
  n.get("frail", k.frail, 0, 10);
  byType(n, "weak", k.weak, 0, 10);
  n.get("stun", k.stun);
  n.get("blind", k.blind);
  n.get("root", k.root);
  n.get("anchor", k.anchor);
  n.get("skip", k.skip, .2f, 10);
  n.get("strike", k.strike, 0, 200);
  if (k.strike > 0 && k.skip <= 0) n.at("strike").fail("goes with \"skip\"");
  if (k.skip > 0 && (!k.limited() || k.most < 2 || n.has("full"))) n.at("skip").fail("needs a number of \"stacks\" and doesn't go with \"full\"");
  if (n.has("full")) {
    if (!k.limited()) n.at("full").fail("needs a number of \"stacks\"");
    const Node f = n.at("full").object();
    f.known({"what", "time"});
    k.full = f.at("what").string(), k.fullTime = f.at("time").number(.05f, 600);
  }
  return k;
}

Stats readStats(const Node& n, bool gift = false) {
  if (!gift) n.object().known({"health", "vigor", "regen", "speed", "damage", "resist", "leech", "rate", "ammo", "cooldown", "dash", "items", "effects", "abilities", "size", "range", "tough", "mend", "monsters"});
  Stats s;
  n.get("health", s.health, -1000, 1000), n.get("regen", s.regen, 0, 1000);
  byType(n, "damage", s.damage, -.9f, 10), byType(n, "resist", s.resist, -1, .8f), byType(n, "leech", s.leech, 0, 1);
  for (const auto& [key, to] : {std::pair{"vigor", &s.vigor}, {"speed", &s.speed}, {"rate", &s.rate}, {"ammo", &s.ammo}, {"cooldown", &s.cooldown}, {"dash", &s.dash}, {"items", &s.items}, {"effects", &s.effects}, {"abilities", &s.abilities}, {"size", &s.size}, {"range", &s.range}, {"tough", &s.tough}, {"mend", &s.mend}, {"monsters", &s.monsters}})
    n.get(key, *to, -.5f, 2);
  return s;
}

void readHangar(const Node& n, HangarDef& g) {
  n.object().known({"choose", "place", "arrive", "reach", "charge", "keeps", "refits"});
  n.get("choose", g.choose, 1, 60), n.get("place", g.place, 1, 60), n.get("arrive", g.arrive, .1f, 5), n.get("reach", g.reach, 1, 100), n.get("charge", g.charge, 0, 10), n.get("keeps", g.keeps);
  const char* slots[kInputSlots] = {"attack", "skill", "dash", "skill2", "skill3", "ult"};
  each(n, "refits", [&](const Node& one) {
    one.object().known({"id", "name", "about", "icon", "most", "weight", "stats", "for", "gift", "count", "fan", "seek", "use"});
    RefitDef r;
    r.id = one.at("id").string(), r.name = one.at("name").string(), r.about = one.at("about").string(), r.icon = one.at("icon").string();
    if (one.has("most")) r.most = int(one.at("most").number(1, 9));
    one.get("weight", r.weight, .01f, 100);
    if (one.has("stats")) r.stats = readStats(one.at("stats"));
    if (one.has("for")) {
      const std::string key = one.at("for").string();
      r.slot = -1;
      for (int s = 0; s < kInputSlots; ++s) if (key == slots[s]) r.slot = s;
      if (r.slot < 0) one.at("for").fail("must be attack, skill, dash, skill2, skill3 or ult");
    }
    if (one.has("gift")) {
      one.at("gift").object().known({"damage", "leech", "cooldown", "effects", "abilities", "size", "range"});
      if (r.slot <= Slot::Attack) one.at("gift").fail("needs \"for\" with something else than the attack; what makes the attack better goes into \"stats\"");
      r.gift = readStats(one.at("gift"), true);
    }
    if (one.has("count")) r.count = int(one.at("count").number(0, 8));
    one.get("fan", r.fan, 0, 180, kDeg), one.get("seek", r.seek, 0, 1440, kDeg), one.get("use", r.use);
    if (!r.use.empty() && (r.most != 1 || r.slot <= Slot::Attack)) one.at("use").fail("needs \"for\" with something else than the attack, and can only be built in once");
    if (std::any_of(g.refits.begin(), g.refits.end(), [&](const RefitDef& o) { return o.id == r.id; })) one.at("id").fail("is used twice");
    if (g.refits.size() >= size_t(kRefits)) n.at("refits").fail("must not hold more than " + std::to_string(kRefits));
    g.refits.push_back(std::move(r));
  });
  if (g.refits.size() < size_t(kOffered)) n.at("refits").fail("must hold at least " + std::to_string(kOffered));
}

void readCharacter(const Node& n, CharacterDef& c) {
  n.known({"id", "name", "model", "modelScale", "modelYaw", "health", "speed", "radius", "color", "clips", "abilities", "swapped", "rage", "grit", "flat", "hangar",
           "things", "beam", "creature", "hidden", "girth", "finds", "blind", "lasting", "deck", "grow", "pack", "bonus", "resist", "leech", "eyes", "tall", "sheath", "glide", "chased", "coil", "music", "swarm", "wings", "clock", "court", "bell"});
  c.id = n.at("id").string();
  c.name = n.at("name").string();
  c.model = n.at("model").string();
  n.get("modelScale", c.modelScale, .001f, 1000);
  n.get("modelYaw", c.modelYaw, -360, 360, kDeg);
  n.get("health", c.health, 1, 100000);
  n.get("speed", c.speed, .1f, 30);
  n.get("radius", c.radius, .1f, 3);
  if (n.has("color")) c.color = n.at("color").vec3(0, 10);
  if (n.has("clips")) {
    const Node clips = n.at("clips").object();
    for (const auto& item : clips.j->items()) c.clips.emplace_back(item.key(), clips.at(item.key()).string());
    clips.at("idle");
  } else {
    for (const char* role : {"idle", "run", "attack", "dash", "cast", "hit", "death"}) c.clips.emplace_back(role, role);
  }
  if (n.has("rage")) {
    const Node r = n.at("rage").object();
    r.known({"full", "calm", "decay", "lasts", "refill", "speed", "reload", "clipPrefix", "meter"});
    c.rage.full = r.at("full").number(1, 100000);
    r.get("calm", c.rage.calm, 0, 600);
    r.get("decay", c.rage.decay, 0, 10);
    r.get("lasts", c.rage.lasts, .5f, 600);
    r.get("refill", c.rage.refill, 0, 1);
    r.get("speed", c.rage.speed, .1f, 3);
    r.get("reload", c.rage.reload, .1f, 10);
    r.get("clipPrefix", c.rage.clipPrefix);
    r.get("meter", c.rage.meter);
  }
  if (n.has("music")) {
    const Node m = n.at("music").object();
    m.known({"speeds", "hands", "levels", "good", "poor", "carry", "cut", "jam", "calm", "stages", "encores", "ovation", "breath", "swell"});
    each(m, "levels", [&](const Node& one) { c.music.levels.push_back(one.number(.1f, 5)); });
    if (c.music.levels.empty() || c.music.levels.size() > 16) m.at("levels").fail("must hold between one and 16 strengths");
    each(m, "speeds", [&](const Node& one) {
      one.object().known({"name", "power", "beats"});
      MusicDef::Speed s{one.at("name").string(), one.at("power").number(.1f, 5), {}};
      each(one, "beats", [&](const Node& beat) { s.beats.push_back(int(beat.number(12, 120))); });
      if (s.beats.size() != c.music.levels.size()) one.at("beats").fail("must hold one for each of \"levels\"");
      for (const int beat : s.beats) if (std::find(c.music.tempos.begin(), c.music.tempos.end(), beat) == c.music.tempos.end()) c.music.tempos.push_back(beat);
      c.music.speeds.push_back(std::move(s));
    });
    if (c.music.speeds.size() < 2 || c.music.speeds.size() > 8) m.at("speeds").fail("must hold between two and eight");
    const int quickest = *std::min_element(c.music.tempos.begin(), c.music.tempos.end());
    const Node hands = m.at("hands");
    if (hands.array() != size_t(MusicDef::kHands)) hands.fail("must hold an easy and a hard one");
    for (size_t i = 0; i < size_t(MusicDef::kHands); ++i) {
      const Node one = hands.at(i).object();
      one.known({"name", "power", "sharp", "near", "late", "miss", "stray", "mend", "lead"});
      MusicDef::Hand& h = c.music.hands[i];
      h.name = one.at("name").string(), h.power = one.at("power").number(.1f, 5);
      h.sharp = int(one.at("sharp").number(1, 20));
      h.near = int(one.at("near").number(float(h.sharp), float(quickest / 2 - 1)));
      h.late = int(one.at("late").number(0, 6));
      h.miss = one.at("miss").number(0, 1), h.stray = one.at("stray").number(0, 1), h.mend = one.at("mend").number(0, 1);
      if (one.has("lead")) h.lead = int(one.at("lead").number(0, 8));
    }
    m.get("good", c.music.good, 0, 1);
    m.get("poor", c.music.poor, 0, c.music.good);
    m.get("carry", c.music.carry, 0, 60);
    if (m.has("encores")) c.music.encores = int(m.at("encores").number(0, float(c.music.levels.size() - 1)));
    m.get("ovation", c.music.ovation, 0, 1);
    m.get("breath", c.music.breath, 0, 60);
    m.get("cut", c.music.cut, 0, 1);
    if (m.has("swell")) {
      const Node one = m.at("swell").object();
      one.known({"every", "beats", "boost"});
      c.music.swell.every = int(one.at("every").number(2, 64)), c.music.swell.beats = int(one.at("beats").number(1, float(c.music.swell.every - 1))), c.music.swell.boost = one.at("boost").number(0, 5);
    }
    if (m.has("jam")) c.music.jam = int(m.at("jam").number(0, 120));
    m.get("calm", c.music.calm, 1.5f, 60);
    each(m, "stages", [&](const Node& one) {
      one.object().known({"run", "boost"});
      const MusicDef::Stage s{int(one.at("run").number(1, 999)), one.at("boost").number(0, 5)};
      if (!c.music.stages.empty() && s.run <= c.music.stages.back().run) one.fail("must need a longer run than the stage before");
      c.music.stages.push_back(s);
    });
  }
  n.get("hidden", c.hidden);
  if (n.has("sheath")) {
    const Node s = n.at("sheath").object();
    s.known({"speed"});
    c.sheath.there = true;
    s.get("speed", c.sheath.speed, 0, 3);
  }
  n.get("blind", c.blind);
  n.get("eyes", c.eyes.height, .3f, 3);
  c.tall = std::max(1.8f, c.radius * 3.f);         // the big ones among the creatures
  n.get("tall", c.tall, .2f, 20);
  byType(n, "bonus", c.bonus, -.9f, 10);
  byType(n, "resist", c.resist, -10, .9f);
  byType(n, "leech", c.leech, 0, 10);
  if (n.has("lasting")) for (const auto& item : n.at("lasting").object().j->items()) c.lasting.push_back(readLasting(n.at("lasting").at(item.key()), item.key()));
  n.get("girth", c.girth, 0, 3);
  if (n.has("beam")) {
    const Node b = n.at("beam").object();
    b.known({"length", "halfAngle", "hunts", "dark", "near", "charge", "idle", "most"});
    b.get("length", c.beam.length, 0, 100);
    b.get("halfAngle", c.beam.halfAngle, 0, 180, kDeg);
    b.get("hunts", c.beam.hunts, 0, 10);
    b.get("dark", c.beam.dark);
    b.get("near", c.beam.near, 0, 100);
    b.get("charge", c.beam.charge, 0, 10);
    b.get("idle", c.beam.idle, 0, 10);
    b.get("most", c.beam.most, 0, 100);
    if ((c.beam.charge > 0) != (c.beam.most > 0)) b.at(c.beam.charge > 0 ? "charge" : "most").fail("needs both charge and most above zero");
    if (c.beam.dark && c.beam.length <= 0) b.at("dark").fail("needs a \"length\" above zero");
  }
  if (n.has("chased")) {
    const Node b = n.at("chased").object();
    b.known({"what", "halfAngle"});
    c.chased.what = b.at("what").string();
    c.chased.halfAngle = b.at("halfAngle").number(1, 180) * kDeg;
  }
  if (n.has("creature")) {
    const Node s = n.at("creature").object();
    s.known({"life", "enter", "boss", "flies", "kind", "cuts", "falls", "gold", "hover"});
    if (s.has("gold")) c.summon.gold = int(s.at("gold").number(0, 100000));
    c.summon.life = s.at("life").number(.1f, 3600);
    s.get("enter", c.summon.enter, 0, 30);
    s.get("boss", c.summon.boss);
    s.get("flies", c.summon.flies);
    s.get("kind", c.summon.kind);
    s.get("cuts", c.summon.cuts, 0, 1);
    s.get("hover", c.summon.hover, 0, 8);
    if (s.has("falls")) for (size_t i = 0, count = s.at("falls").array(); i < count; ++i) {
      c.summon.falls.push_back(readEffect(s.at("falls").at(i), 60, DamageType::Magical));
      if (c.summon.falls.back().kind != EffectKind::AreaBurst) s.at("falls").at(i).fail("must be an area_burst");
    }
    c.hidden = true;
  }
  if (n.has("things")) for (const auto& item : n.at("things").object().j->items()) c.things.push_back(readThing(n.at("things").at(item.key()), item.key()));
  if (n.has("grit")) {
    const Node g = n.at("grit").object();
    g.known({"share", "time"});
    c.grit.share = g.at("share").number(0, .9f);
    c.grit.time = g.at("time").number(.1f, 60);
  }
  if (n.has("finds")) {
    const Node f = n.at("finds").object();
    f.known({"start", "most", "every", "chests", "damage"});
    c.finds.start = int(f.at("start").number(0, 20));
    c.finds.most = int(f.at("most").number(1, 20));
    c.finds.every = f.at("every").number(.5f, 600);
    for (const auto& item : f.at("chests").object().j->items()) c.finds.chests.push_back({item.key(), -1, f.at("chests").at(item.key()).number(.01f, 1000)});
    if (f.has("damage")) weights(f.at("damage"), c.finds.damage, .1f, 10);
  }
  if (n.has("glide")) {
    const Node g = n.at("glide").object();
    g.known({"height", "inside", "sink", "dive", "speed"});
    c.glide.height = g.at("height").number(3, 60);
    g.get("inside", c.glide.inside, .05f, 5);
    g.get("sink", c.glide.sink, .2f, 50);
    g.get("dive", c.glide.dive, .2f, 50);
    g.get("speed", c.glide.speed, .5f, 50);
  }
  if (n.has("coil")) {
    const Node g = n.at("coil").object();
    g.known({"most", "start", "length", "thick", "ahead", "behind", "head", "turn", "stronger", "again", "farther", "reach", "apart", "left", "soft"});
    CoilDef& k = c.coil;
    const auto pair = [&](const char* key, float (&to)[2], float lo, float hi, float scale = 1) {
      if (!g.has(key)) return;
      if (g.at(key).array() != 2) g.at(key).fail("must hold two numbers: for no size at all, and for the full one");
      for (size_t i = 0; i < 2; ++i) to[i] = g.at(key).at(i).number(lo, hi) * scale;
    };
    k.most = g.at("most").number(1, 1000);
    g.get("start", k.start, 0, k.most);
    pair("length", k.length, 1, 40), pair("thick", k.thick, .1f, 1.5f), pair("ahead", k.ahead, 0, 4), pair("behind", k.behind, 0, 4), pair("head", k.head, 0, 2), pair("turn", k.turn, 30, 1440, kDeg);
    g.get("stronger", k.stronger, 0, 10), g.get("again", k.again, .1f, 10), g.get("farther", k.farther, 0, 2);
    g.get("reach", k.reach, .3f, 10), g.get("apart", k.apart, 1.5f, 50), g.get("left", k.left, 0, 1), g.get("soft", k.soft, 0, 3);
    if (c.eyes.exists()) n.at("coil").fail("doesn't go with \"eyes\"");
  }
  if (n.has("grow")) {
    const Node g = n.at("grow").object();
    g.known({"thing", "cooldown", "sooner", "stack", "most", "reach", "near", "stronger", "farther"});
    c.grow.thing = g.at("thing").string();
    g.get("cooldown", c.grow.cooldown, .1f, 600);
    g.get("sooner", c.grow.sooner, .1f, 600);
    g.get("stack", c.grow.stack, 0, 10);
    if (g.has("most")) c.grow.most = int(g.at("most").number(1, 9));
    g.get("reach", c.grow.reach, .5f, 20);
    g.get("near", c.grow.near, .1f, 10);
    g.get("stronger", c.grow.stronger, 0, 5);
    g.get("farther", c.grow.farther, 0, 10);
  }
  n.get("flat", c.flat);
  if (n.has("hangar")) readHangar(n.at("hangar"), c.hangar);
  n.get("wings", c.wings);
  if (n.has("swarm")) {
    const Node g = n.at("swarm").object();
    g.known({"fly", "most", "start", "body", "hard", "sight", "hunts", "reach", "apart", "joins", "loses", "slows", "slow", "quick", "dread", "worse", "near", "crowd", "unseen", "startle"});
    SwarmDef& s = c.swarm;
    s.fly = g.at("fly").string();
    if (g.has("most")) s.most = int(g.at("most").number(1, 8));
    if (g.has("start")) s.start = int(g.at("start").number(1, float(s.most)));
    g.get("body", s.body, .01f, 1), g.get("hard", s.hard, 0, .9f), g.get("sight", s.sight, 0, 40), g.get("hunts", s.hunts, 1, 100), g.get("reach", s.reach, 1, 40), g.get("apart", s.apart, .3f, 8), g.get("joins", s.joins, 0, 20), g.get("loses", s.loses, s.joins, 100);
    g.get("slows", s.slows, 1.5f, 20), g.get("slow", s.slow, .2f, 4), g.get("quick", s.quick, .5f, 3);
    if (g.has("dread")) s.dread = g.at("dread").string();
    g.get("worse", s.worse, 0, 1), g.get("near", s.near, .5f, 20), g.get("crowd", s.crowd, 0, 10), g.get("unseen", s.unseen, 0, 5);
    if (g.has("startle")) s.startle = int(g.at("startle").number(0, 20));
  }
  if (n.has("clock")) {
    const Node g = n.at("clock").object();
    g.known({"counter", "faster", "most", "heavier", "back", "wide", "then", "doubled", "share", "due", "door", "wait", "leash", "lapse", "price", "worn", "rehearsed", "grows", "widest", "drag"});
    ClockDef& k = c.clock;
    k.counter = g.at("counter").string();
    g.get("faster", k.faster, 0, 1), g.get("most", k.most, 0, 3), g.get("heavier", k.heavier, 0, 1), g.get("back", k.back, 1, 8), g.get("wide", k.wide, 1, 12), g.get("then", k.then, 0, 3);
    g.get("share", k.share, 0, 3), g.get("due", k.due, 1, 30), g.get("door", k.door, .3f, 4), g.get("wait", k.wait, 0, 5), g.get("leash", k.leash, .3f, 10), g.get("lapse", k.lapse, 0, .5f), g.get("price", k.price, 0, .9f);
    g.get("doubled", k.doubled, 0, 3), g.get("worn", k.worn, 0, 3), g.get("rehearsed", k.rehearsed, 0, 3), g.get("grows", k.grows, 0, 10), g.get("widest", k.widest, .5f, 20), g.get("drag", k.drag, 0, 1);
  }
  if (n.has("court")) {
    const Node g = n.at("court").object();
    g.known({"grows", "fades", "after", "wide", "far", "acts", "sane", "weak", "copies", "apart", "choose", "script", "chorus", "madness"});
    CourtDef& k = c.court;
    k.grows = g.at("grows").number(.001f, 10);
    g.get("fades", k.fades, 0, 10), g.get("after", k.after, 0, 30), g.get("wide", k.wide, 1, 180, kDeg), g.get("far", k.far, 1, 100), g.get("weak", k.weak, 0, 5);
    if (g.has("acts")) {
      if (g.at("acts").array() != 2) g.at("acts").fail("must hold two shares of the meter, where the first and the second act begin");
      k.acts[0] = g.at("acts").at(0).number(.01f, 1), k.acts[1] = g.at("acts").at(1).number(k.acts[0], 1);
    }
    g.get("sane", k.sane, 0, .99f), g.get("apart", k.apart, .5f, 10), g.get("choose", k.choose, .5f, 30);
    if (g.has("copies")) {
      if (g.at("copies").array() != 3) g.at("copies").fail("must hold three numbers, one for each act");
      for (int i = 0; i < 3; ++i) k.copies[i] = int(g.at("copies").at(i).number(0, 4));
    }
    if (g.has("chorus")) k.chorus = int(g.at("chorus").number(0, 12));
    k.script = g.at("script").string(), k.madness = g.at("madness").string();
  }
  if (n.has("bell")) {
    const Node g = n.at("bell").object();
    g.known({"chain", "reeled", "radius", "pull", "drag", "slow", "full", "most", "keeps", "wall", "again", "glide", "louder", "holds"});
    BellDef& k = c.bell;
    k.chain = g.at("chain").number(1, 12);
    g.get("reeled", k.reeled, .8f, k.chain), g.get("radius", k.radius, .1f, 1.5f), g.get("pull", k.pull, 1, 200), g.get("drag", k.drag, 0, 20);
    g.get("slow", k.slow, 0, 50), g.get("full", k.full, k.slow + .5f, 60), g.get("most", k.most, k.full, 60);
    g.get("keeps", k.keeps, 0, 1), g.get("wall", k.wall, 0, 1), g.get("again", k.again, .1f, 10), g.get("glide", k.glide, 1, 200), g.get("louder", k.louder, 0, 5), g.get("holds", k.holds, 0, 1);
    if (c.eyes.exists() || c.coil.exists() || c.flat) n.at("bell").fail("doesn't go with \"eyes\", \"coil\" or \"flat\"");
  }
  if (n.has("pack")) c.pack = int(n.at("pack").number(1, 6));
  const Node abilities = n.at("abilities").object();
  const char* names[SlotCount] = {"attack", "skill", "dash", "skill2", "skill3", "ult", "alt_attack", "swap_back"};
  abilities.known({names[0], names[1], names[2], names[3], names[4], names[5], names[6], names[7]});
  bool swaps = false;
  for (int s = 0; s < SlotCount; ++s) {
    if ((s > Dash || (s != Attack && c.summon.life > 0)) && !abilities.has(names[s])) continue;
    const Node one = abilities.at(names[s]);
    // A weapon is what the attack button uses. Creatures are called by an ability, so all they do is magical.
    const DamageType type = (s == Attack || s == AltAttack) && c.summon.life <= 0 ? DamageType::Physical : DamageType::Magical;
    if (one.j->is_array()) {                     // a list of choices
      if (one.array() == 0 || s >= kInputSlots || one.array() > 32) one.fail(s >= kInputSlots ? "can't be a list" : "must hold between 1 and 32 choices");
      c.abilities[s] = readAbility(one.at(size_t(0)), c, type);
      for (size_t i = 1; i < one.array(); ++i) c.more[s].push_back(readAbility(one.at(i), c, type));
      for (const AbilityDef& a : c.more[s]) if (a.onRelease != c.abilities[s].onRelease || a.charges != c.abilities[s].charges) one.fail("holds choices that differ in onRelease or charges");
      for (int i = 0; i < c.choices(s); ++i) if (s != Attack && c.ability(s, i).missed > 0) one.at(size_t(i)).at("missed").fail("only works for \"attack\"");
      if (s == Attack && one.array() > 8) one.fail("can hold at most 8 weapons");
      for (size_t i = size_t(kCarried) - 1; i < c.more[s].size(); ++i) if (c.more[s][i].rest > 0) one.at(i + 1).at("rest").fail("only works for the first eight choices");
      for (int i = 0; i < c.choices(s); ++i) if (c.ability(s, i).perShot) one.at(size_t(i)).at("perShot").fail("only works for a character with a single weapon");
      for (size_t i = size_t(kCarried) - 1; i < c.more[s].size(); ++i) if (c.more[s][i].found > 0) one.at(i + 1).at("found").fail("only works for the first eight choices");
      if (s == Attack && c.abilities[s].found > 0) one.at(size_t(0)).at("found").fail("can't be used for the first weapon; everybody starts with that one");
      continue;
    }
    c.abilities[s] = readAbility(one, c, type);
    if (s != Attack && c.abilities[s].missed > 0) abilities.at(names[s]).at("missed").fail("only works for \"attack\"");
    if (c.abilities[s].ammo && (s == Attack || c.rockets() != s || c.abilities[Attack].shells > 0)) abilities.at(names[s]).at("ammo").fail("only works for a single ability, of a character whose \"attack\" needs no ammo");
    if (s != Attack && c.abilities[s].heat.exists()) abilities.at(names[s]).at("heat").fail("only works for \"attack\"");
    if (s != Attack && c.abilities[s].shells > 0) abilities.at(names[s]).at("shells").fail("only works for \"attack\"");
    if (c.abilities[s].inLeap && (s != AltAttack || c.abilities[Dash].hop.window <= 0)) abilities.at(names[s]).at("inLeap").fail("only works for \"alt_attack\" of a character whose \"dash\" has \"hop\"");
    for (const Effect& e : c.abilities[s].effects) {
      if (e.kind != EffectKind::SwapWeapon) continue;
      const bool out = s == Ult || s == Skill || s == Skill2 || s == Skill3;
      if ((e.shots > 0) != out || (e.shots == 0) != (s == SwapBack)) abilities.at(names[s]).fail("may not swap weapons like this: a skill or \"ult\" takes the other weapon out with \"shots\" above zero, \"swap_back\" puts it away with 0");
      if (out && swaps) abilities.at(names[s]).fail("is the second ability that takes the other weapon out; there can only be one");
      if (out) swaps = true, c.swap.slot = s;
    }
  }
  for (size_t r = 0; r < c.hangar.refits.size(); ++r) {
    RefitDef& each = c.hangar.refits[r];
    const Node one = n.at("hangar").at("refits").at(r);
    if (each.slot > 0 && !c.abilities[each.slot].exists()) one.at("for").fail("names an ability that this character doesn't have");
    if (each.use.empty()) continue;
    for (int i = 1; i < c.choices(each.slot); ++i) if (c.ability(each.slot, i).id == each.use && c.ability(each.slot, i).from == AbilityDef::From::Fitted) each.pick = i;
    if (each.pick == 0) one.at("use").fail("names no choice of that ability that is `from` \"fitted\"");
  }
  for (int s = 0; s < kInputSlots; ++s) for (int i = 0; i < c.choices(s); ++i) for (const Effect& e : c.ability(s, i).effects)
    if (e.kind == EffectKind::Refit && (s != Ult || !c.hangar.exists())) abilities.at(names[s]).fail("may only hold a refit if it is \"ult\" and the character has \"hangar\"");
  for (int s = 0; s < kInputSlots; ++s) for (int i = 0; i < c.choices(s); ++i) for (const Effect& e : c.ability(s, i).effects) {
    const int only = e.kind == EffectKind::Slip ? int(Dash) : e.kind == EffectKind::Hatch ? int(Skill2) : e.kind == EffectKind::Post ? int(Skill3) : e.kind == EffectKind::Frenzy ? int(Ult) : s;
    if (only != s || (only != Attack && e.kind >= EffectKind::Slip && e.kind <= EffectKind::Frenzy && !c.swarm.exists())) abilities.at(names[s]).fail("holds an effect for a character with \"swarm\": a slip is its \"dash\", hatch its \"skill2\", post its \"skill3\", and frenzy its \"ult\"");
    if (e.kind >= EffectKind::Window && e.kind <= EffectKind::Still && (!c.clock.exists() || s == Attack || (e.kind == EffectKind::Window && &e != &c.ability(s, i).effects.front()))) abilities.at(names[s]).fail("holds an effect for a skill or the \"ult\" of a character with \"clock\"; a window has to be the first one");
    if ((e.kind == EffectKind::Script || e.kind == EffectKind::Mask) && (!c.court.exists() || s == Attack || s == Dash)) abilities.at(names[s]).fail("holds an effect for a skill or the \"ult\" of a character with \"court\"");
    if (e.spends && !c.swarm.exists() && c.summon.life <= 0) abilities.at(names[s]).fail("may only have \"spends\" for one body of a swarm");
  }
  for (int s = 0; s < kInputSlots; ++s) for (int i = 0; i < c.choices(s); ++i) for (const Effect& e : c.ability(s, i).effects)
    if (e.kind == EffectKind::Rift && (s != Ult || !c.glide.exists())) abilities.at(names[s]).fail("may only hold a rift if it is \"ult\" and the character has \"glide\"");
  // So is a clapper: it does its harm by itself, and the attack key only shortens its chain.
  for (int s = 0; s < kInputSlots; ++s) for (int i = 0; i < c.choices(s); ++i) for (const Effect& e : c.ability(s, i).effects) {
    if (e.kind >= EffectKind::Swing && e.kind <= EffectKind::Toll && !c.bell.exists()) abilities.at(names[s]).fail("holds an effect that needs a character with \"bell\"");
    if (c.bell.exists() && ((e.kind == EffectKind::Swing) != (s == Attack) || (e.kind == EffectKind::Ride) != (s == Dash))) abilities.at(names[s]).fail("is not what \"bell\" needs: \"attack\" is a swing, \"dash\" a ride, and no other ability is one of those");
    if (c.bell.exists() && e.kind == EffectKind::Recall && c.ability(s, i).from != AbilityDef::From::Away) abilities.at(names[s]).fail("may only call the clapper back with a choice that is `from` \"away\"");
  }
  // The body is the weapon and the sprint is held, so both keys work without a cast. The rest of these effects need the body.
  for (int s = 0; s < kInputSlots; ++s) for (int i = 0; i < c.choices(s); ++i) for (const Effect& e : c.ability(s, i).effects) {
    const bool touch = e.kind == EffectKind::Touch, sprint = e.kind == EffectKind::Sprint;
    if (e.kind >= EffectKind::Touch && e.kind <= EffectKind::Hood && !c.coil.exists()) abilities.at(names[s]).fail("holds an effect that needs a character with \"coil\"");
    if (c.coil.exists() && (touch != (s == Attack) || sprint != (s == Dash) || (e.kind == EffectKind::Storm && (s != Ult || &e != &c.ability(s, i).effects.front())))) abilities.at(names[s]).fail("is not what \"coil\" needs: \"attack\" is a touch, \"dash\" a sprint, a storm is the first effect of \"ult\", and no other ability is one of those");
  }
  if (n.has("deck")) {
    const Node d = n.at("deck").object();
    d.known({"start", "hand", "opening", "most", "copies", "every", "first", "offer", "decide", "cards", "art"});
    DeckDef& k = c.deck;
    if (d.has("hand")) k.hand = int(d.at("hand").number(1, 9));
    if (d.has("opening")) k.opening = int(d.at("opening").number(0, k.hand));
    if (d.has("most")) k.most = int(d.at("most").number(1, 60));
    if (d.has("copies")) k.copies = int(d.at("copies").number(1, 60));
    d.get("every", k.every, .2f, 600);
    d.get("first", k.first, 0, 600);
    d.get("offer", k.offer, 1, 600);
    d.get("decide", k.decide, 1, 600);
    d.get("art", k.art);
    for (const auto& item : d.at("cards").object().j->items()) {
      DeckDef::Card one{item.key(), -1, d.at("cards").at(item.key()).number(.01f, 1000)};
      for (int s = Skill; s < kInputSlots; ++s) for (int i = 0; i < std::min(kCarried, c.choices(s)); ++i) if (c.ability(s, i).exists() && c.ability(s, i).id == one.id) one.code = s * kCarried + i;
      if (one.code < 0) d.at("cards").at(item.key()).fail("names no ability with choices of this character (only the first eight of a slot can be cards)");
      AbilityDef& a = one.code % kCarried ? c.more[one.code / kCarried][size_t(one.code % kCarried - 1)] : c.abilities[one.code / kCarried];
      a.found = k.hand;                          // it has to be in the hand
      k.cards.push_back(std::move(one));
    }
    if (k.cards.empty() || k.cards.size() > 60) d.at("cards").fail("must hold between 1 and 60 cards");
    int all = 0;
    const Node start = d.at("start").object();
    start.known({names[1], names[3], names[4], names[5]});
    for (int s = Skill; s < kInputSlots; ++s) if (start.has(names[s])) all += k.start[s] = int(start.at(names[s]).number(0, 30));
    if (all < 1 || all > k.most) start.fail("must add up to at least one card and no more than \"most\"");
  }
  if (swaps) {
    abilities.at("alt_attack"), abilities.at("swap_back");
    if (c.abilities[SwapBack].effects[0].kind != EffectKind::SwapWeapon) abilities.at("swap_back").fail("must hold a swap_weapon effect");
  }
  if (n.has("swapped")) {
    const Node w = n.at("swapped").object();
    w.known({"name", "clipPrefix", "speed"});
    w.get("name", c.swap.name);
    w.get("clipPrefix", c.swap.clipPrefix);
    w.get("speed", c.swap.speed, .1f, 3);
  }
}

void readArena(const Node& n, ArenaDef& a) {
  constexpr float kFar = 1000;
  a.name = n.at("name").string();
  a.title = a.name;
  n.get("title", a.title);
  n.get("environment", a.environment);
  a.half = n.at("half").vec2(3, 200);
  each(n, "walls", [&](const Node& w) { a.walls.push_back(readWall(w)); });
  each(n, "props", [&](const Node& p) {
    p.object();
    PropDef prop;
    prop.model = p.at("model").string();
    prop.pos = p.at("pos").vec3(-kFar, kFar);
    p.get("yaw", prop.yaw, -360, 360, kDeg);
    if (p.has("scale")) {
      const Node s = p.at("scale");
      prop.scale = s.j->is_array() ? s.vec3(.0001f, kFar) : glm::vec3(s.number(.0001f, kFar));
    }
    p.get("shadow", prop.shadow);
    p.get("thin", prop.thin);
    p.get("reach", prop.reach, 0, kFar);
    readStuff(p, prop.stuff, prop.health, p.has("on"));
    p.get("size", prop.size, .05f, 10);
    if (p.has("on")) for (size_t i = 0, count = p.at("on").array(); i < count; ++i) prop.on.push_back(int(p.at("on").at(i).number(0, float(a.walls.size()) - 1)));
    a.props.push_back(std::move(prop));
  });
  if (n.has("look")) {
    const Node l = n.at("look").object();
    l.known({"sunDir", "sunColor", "ambient", "skyTint", "canopy", "fogColor", "fogDensity", "exposure", "mist", "shafts", "lake", "cover", "coverHalf", "chart"});
    LookDef& k = a.look;
    if (l.has("sunDir")) k.sunDir = l.at("sunDir").vec3(-1, 1);
    if (l.has("sunColor")) k.sunColor = l.at("sunColor").vec3(0, 100);
    if (l.has("skyTint")) k.skyTint = l.at("skyTint").vec3(0, 10);
    if (l.has("fogColor")) k.fogColor = l.at("fogColor").vec3(0, 10);
    l.get("ambient", k.ambient, 0, 10); l.get("canopy", k.canopy, 0, 1); l.get("fogDensity", k.fogDensity, 0, 1); l.get("exposure", k.exposure, .05f, 10);
    l.get("mist", k.mist, 0, 10); l.get("shafts", k.shafts, 0, 10); l.get("lake", k.lake, -kFar, 0);
    l.get("cover", k.cover); l.get("chart", k.chart);
    if (l.has("coverHalf")) k.coverHalf = l.at("coverHalf").vec2(1, kFar);
  }
  each(n, "lights", [&](const Node& l) {
    l.object();
    LightDef light;
    light.pos = l.at("pos").vec3(-kFar, kFar);
    if (l.has("color")) light.color = l.at("color").vec3(0, 1000);
    l.get("radius", light.radius, .01f, kFar);
    l.get("flicker", light.flicker);
    if (l.has("of")) light.of = int(l.at("of").number(0, float(a.props.size()) - 1));
    a.lights.push_back(light);
  });
  n.get("knell", a.knell, 0, 600), n.get("stride", a.stride, 0, 2), n.get("limit", a.limit, 10, 3600);
  if (n.has("prize")) {
    const Node p = n.at("prize").object();
    p.known({"at", "radius", "height", "first", "every", "gold"});
    a.prize.pos = p.at("at").vec2(-kFar, kFar), a.prize.radius = 3;
    p.get("radius", a.prize.radius, .5f, 20), p.get("height", a.prize.height, 0, 20), p.get("first", a.prize.first, 1, 3600), p.get("every", a.prize.every, 10, 3600);
    float gold = float(a.prize.gold);
    p.get("gold", gold, 0, 10000), a.prize.gold = int(gold);
  }
  if (n.has("crates")) {
    const Node c = n.at("crates").object();
    c.known({"start", "most", "every"});
    a.crates.start = int(c.at("start").number(0, 100)), a.crates.most = int(c.at("most").number(1, 100)), a.crates.every = c.at("every").number(.5f, 3600);
  }
  each(n, "camps", [&](const Node& c) {
    c.object().known({"at", "who"});
    ArenaDef::Camp camp;
    camp.pos = c.at("at").vec2(-kFar, kFar);
    if (overlaps(a, camp.pos, .45f, true)) c.fail("lies inside a wall or outside the arena");
    each(c, "who", [&](const Node& id) { camp.who.push_back(id.string()); });
    if (camp.who.empty() || camp.who.size() > 8) c.fail("needs one to eight creatures in \"who\"");
    a.camps.push_back(std::move(camp));
  });
  const Node spawns = n.at("spawns");
  if (spawns.array() < 2) spawns.fail("must hold at least two points");
  each(n, "spawns", [&](const Node& s) {
    const glm::vec2 p = s.vec2(-kFar, kFar);
    if (overlaps(a, p, .45f, true)) s.fail("lies inside a wall or outside the arena");
    a.spawns.push_back(p);
  });
}

TrickDef readTrick(const Node& n) {
  n.object().known({"kind", "amount", "time", "most", "range", "start", "every", "stats", "other", "apply", "relic", "does"});
  const char* names[] = {"none", "count", "ledger", "late", "ruin", "root", "kettle", "lantern", "coat", "coin", "moths", "mirror", "thread", "mark", "scars", "double", "streak", "arsenal", "expose", "giant", "egg", "hex", "reaper", "hour", "storm", "bell", "twin", "bank", "ghost", "ring", "tree", "walk", "eclipse", "debt", "dice", "doll"};
  TrickDef t;
  const std::string kind = n.at("kind").string();
  for (size_t i = 1; i < std::size(names); ++i) if (kind == names[i]) t.kind = Trick(i);
  if (t.kind == Trick::None) n.at("kind").fail("is \"" + kind + "\", which is no trick; see enum Trick in src/sim/sim.h");
  n.get("amount", t.amount, 0, t.kind == Trick::Ghost ? 1000.f : 10.f), n.get("time", t.time, .05f, 60), n.get("most", t.most, 0, 1000), n.get("range", t.range, 0, 100), n.get("start", t.start, 0, t.kind == Trick::Tree ? 20.f : 1.f), n.get("every", t.every, .05f, 60), n.get("relic", t.relic);
  if (n.has("does")) {                           // what a blow carries, as for "strike"
    Json blow = *n.at("does").object().j;
    blow["kind"] = "aid";
    t.does = readEffect({&blow, n.at("does").path}, 60, DamageType::Magical);
  }
  if (n.has("stats")) t.stats = readStats(n.at("stats"));
  if (n.has("other")) t.other = readStats(n.at("other"));
  t.apply = readApply(n);
  const auto need = [&](std::initializer_list<const char*> keys) { for (const char* k : keys) n.at(k); };
  switch (t.kind) {
    case Trick::Count: need({"most", "amount"}); break;
    case Trick::Ledger: need({"most", "stats"}); break;
    case Trick::Late: need({"time", "amount"}); break;
    case Trick::Ruin: need({"stats"}); break;
    case Trick::Root: need({"time", "stats"}); break;
    case Trick::Kettle: need({"amount", "most"}); break;
    case Trick::Lantern: need({"time", "amount"}); break;
    case Trick::Coat: need({"stats", "other"}); break;
    case Trick::Coin: need({"amount"}); break;
    case Trick::Moths: need({"most", "time", "range"}); break;
    case Trick::Mirror: need({"range"}); break;
    case Trick::Thread: need({"time", "amount", "most", "range"}); break;
    case Trick::Mark: need({"apply"}); break;
    case Trick::Scars: need({"most"}); if (t.most > .99f) n.at("most").fail("must not be more than 0.99"); break;
    case Trick::Double: need({"range", "amount"}); break;
    case Trick::Streak: need({"most", "stats"}); break;
    case Trick::Arsenal: need({"time", "amount", "stats"}); break;
    case Trick::Expose: need({"apply"}); break;
    case Trick::Giant: need({"amount", "most"}); if (t.amount > 1) n.at("amount").fail("must not be more than 1"); break;
    case Trick::Egg: need({"start", "amount", "time", "most"}); if (t.most < 1) n.at("most").fail("must be at least 1"); break;
    case Trick::Hex: need({"apply", "range"}); break;
    case Trick::Reaper: need({"most", "stats"}); break;
    case Trick::Hour: break;
    case Trick::Storm: need({"relic", "does", "every", "range", "amount", "most"}); break;
    case Trick::Bell: need({"time", "amount", "range"}); break;
    case Trick::Twin: need({"relic", "amount", "range"}); break;
    case Trick::Bank: need({"most", "amount", "range"}); break;
    case Trick::Ghost: need({"time", "amount"}); break;
    case Trick::Ring: need({"relic"}); break;
    case Trick::Tree: need({"relic", "does", "every", "range", "amount", "start"}); break;
    case Trick::Walk: need({"time", "does"}); break;
    case Trick::Eclipse: need({"relic", "does", "every", "apply"}); break;
    case Trick::Debt: need({"time", "amount", "every"}); break;
    case Trick::Dice: need({"amount"}); break;
    case Trick::Doll: need({"relic", "amount", "range"}); break;
    case Trick::None: break;
  }
  return t;
}

PowerDef readPower(const Node& n, Trick trick) {
  n.object().known({"when", "cooldown", "share", "effects", "strike", "stunned", "bot"});
  PowerDef p;
  const std::pair<const char*, When> kinds[] = {{"key", When::Key}, {"hit", When::Hit}, {"weapon_hit", When::Blow}, {"ability_hit", When::Spell}, {"hurt", When::Hurt}, {"low", When::Low},
                                                {"fatal", When::Fatal}, {"cast", When::Cast}, {"dash", When::Dash}, {"round_start", When::Start}, {"own", When::Own}};
  const std::string when = n.at("when").string();
  for (const auto& [name, kind] : kinds) if (when == name) p.when = kind;
  if (!p.exists()) n.at("when").fail("must be key, hit, weapon_hit, ability_hit, hurt, low, fatal, cast, dash or round_start");
  if (p.when == When::Own && trick != Trick::Moths && trick != Trick::Expose && trick != Trick::Dice) n.at("when").fail("can only be \"own\" for the tricks \"moths\", \"expose\" and \"dice\"");
  p.cooldown = n.at("cooldown").number(.5f, 600);
  if (p.when == When::Low || p.when == When::Fatal) p.share = n.at("share").number(.01f, 1);
  n.get("stunned", p.stunned);
  each(n, "effects", [&](const Node& one) {
    p.effects.push_back(readEffect(one, 60, DamageType::Magical));
    const Effect& e = p.effects.back();
    if (e.kind != EffectKind::Aid && e.kind != EffectKind::AreaBurst && e.kind != EffectKind::MeleeCone && e.kind != EffectKind::Projectile && e.kind != EffectKind::Lob && e.kind != EffectKind::Dash)
      one.at("kind").fail("can't be used by an item; use aid, area_burst, melee_cone, projectile, lob or dash");
    if (e.at > 0 || !e.what.empty()) one.at(e.at > 0 ? "at" : "what").fail("can't be used by an item");
  });
  if (n.has("strike")) {                         // what a blow carries, so it needs no kind
    if (p.when != When::Hit && p.when != When::Blow && p.when != When::Spell && p.when != When::Hurt && trick != Trick::Mirror && trick != Trick::Thread) n.at("strike").fail("needs somebody to strike: \"when\" must be hit, weapon_hit, ability_hit or hurt");
    Json blow = *n.at("strike").object().j;
    blow["kind"] = "aid";
    p.strike = readEffect({&blow, n.at("strike").path}, 60, DamageType::Magical), p.strikes = true;
  }
  if (p.effects.empty() && !p.strikes && p.when != When::Fatal && trick == Trick::None) n.fail("does nothing; it needs \"effects\" or a \"strike\"");
  if (n.has("bot")) {
    const Node b = n.at("bot").object();
    b.known({"when", "range"});
    const std::string hint = b.at("when").string();
    if (hint != "near" && hint != "far" && hint != "hurt" && hint != "held") b.at("when").fail("must be near, far, hurt or held");
    p.bot = hint == "near" ? PowerDef::Bot::Near : hint == "far" ? PowerDef::Bot::Far : hint == "hurt" ? PowerDef::Bot::Hurt : PowerDef::Bot::Held;
    b.get("range", p.range, 0, 100);
  } else if (p.when == When::Key) n.at("bot");   // nobody would ever see a bot use it
  return p;
}

FuseDef readFuse(const Node& n) {
  n.object().known({"from", "quest", "amount", "range", "what", "about"});
  FuseDef f;
  each(n, "from", [&](const Node& one) { f.from.push_back(one.string()); });
  if (f.from.empty() || f.from.size() > 3) n.at("from").fail("must name one to three items");
  const char* names[] = {"none", "damage", "weapon", "magic", "taken", "healed", "kills", "ambush", "far", "saved", "walk", "stuns", "casts", "stacks"};
  const std::string quest = n.at("quest").string();
  for (size_t i = 1; i < std::size(names); ++i) if (quest == names[i]) f.quest = Quest(i);
  if (f.quest == Quest::None) n.at("quest").fail("is \"" + quest + "\", which is no quest; see enum Quest in src/sim/sim.h");
  f.amount = n.at("amount").number(1, 100000), f.about = n.at("about").string();
  if (f.quest == Quest::Ambush || f.quest == Quest::Far) f.range = n.at("range").number(.1f, 100);
  if (f.quest == Quest::Stacks) f.what = n.at("what").string();
  return f;
}

void readShop(const Node& n, ShopDef& s) {
  n.known({"gold", "prices", "seconds", "draft", "lasting", "boons", "items"});
  if (n.has("gold")) {
    const Node g = n.at("gold").object();
    g.known({"start", "round", "more", "most", "lost", "back"});
    for (const auto& [key, to] : {std::pair{"start", &s.start}, {"round", &s.round}, {"more", &s.more}, {"most", &s.most}, {"lost", &s.lost}}) if (g.has(key)) *to = int(g.at(key).number(0, 20000));
    g.get("back", s.back, 0, 1);
  }
  if (n.has("prices")) {
    if (n.at("prices").array() != size_t(kTiers)) n.at("prices").fail("must hold a price for each of the four tiers");
    for (size_t i = 0; i < size_t(kTiers); ++i) s.price[i] = int(n.at("prices").at(i).number(0, 20000));
  }
  n.get("seconds", s.seconds, 1, 600);
  if (n.has("draft")) {
    const Node d = n.at("draft").object();
    d.known({"tiers", "seconds"});
    d.get("seconds", s.draftSeconds, 1, 600);
    if (d.has("tiers")) {
      s.draftTiers.clear();
      for (size_t i = 0, count = d.at("tiers").array(); i < count; ++i) s.draftTiers.push_back(int(d.at("tiers").at(i).number(1, float(kTiers))));
      if (s.draftTiers.empty()) d.at("tiers").fail("needs a tier for at least one round");
    }
  }
  if (n.has("lasting")) for (const auto& item : n.at("lasting").object().j->items()) s.lasting.push_back(readLasting(n.at("lasting").at(item.key()), item.key()));
  each(n, "boons", [&](const Node& one) {
    one.object().known({"stats", "odds"});
    Boon b;
    b.stats = readStats(one.at("stats"));
    one.get("odds", b.odds, .01f, 100);
    if (s.boons.size() >= size_t(kBoons)) n.at("boons").fail("must not hold more than " + std::to_string(kBoons));
    s.boons.push_back(std::move(b));
  });
  each(n, "items", [&](const Node& one) {
    one.object().known({"id", "name", "icon", "about", "best", "tier", "group", "from", "stats", "power", "trick", "imbue", "fuse"});
    ItemDef d;
    d.id = one.at("id").string(), d.name = one.at("name").string();
    if (s.find(d.id) >= 0) one.at("id").fail("is used twice");
    d.icon = "ui/items/" + d.id + ".png";
    one.get("icon", d.icon), one.get("about", d.about), one.get("best", d.best), one.get("from", d.from);
    d.tier = int(one.at("tier").number(1, float(kFused)));
    if (one.has("fuse")) d.fuse = readFuse(one.at("fuse"));
    if (one.has("fuse") != (d.tier == kFused)) one.at("tier").fail("must be " + std::to_string(kFused) + " for an item with \"fuse\", and only for those");
    if (one.has("fuse") && (one.has("from") || one.has("imbue"))) one.at("fuse").fail("can't go with \"from\" or \"imbue\"");
    const std::string group = one.at("group").string();
    if (group != "weapon" && group != "body" && group != "abilities") one.at("group").fail("must be weapon, body or abilities");
    d.group = group == "weapon" ? 0 : group == "body" ? 1 : 2;
    if (one.has("stats")) d.stats = readStats(one.at("stats"));
    if (one.has("trick")) d.trick = readTrick(one.at("trick"));
    if (one.has("power")) d.power = readPower(one.at("power"), d.trick.kind);
    const Trick t = d.trick.kind;
    if ((t == Trick::Kettle || t == Trick::Lantern || t == Trick::Coat || t == Trick::Mirror || t == Trick::Thread || t == Trick::Double || t == Trick::Egg || t == Trick::Hex || t == Trick::Hour || t == Trick::Twin || t == Trick::Ring || t == Trick::Tree || t == Trick::Walk || t == Trick::Debt || t == Trick::Doll) && d.power.when != When::Key) one.at("power").at("when").fail("must be \"key\" for this trick");
    if ((t == Trick::Moths || t == Trick::Expose) && d.power.when != When::Own) one.at("power").at("when").fail("must be \"own\" for this trick");
    if (t == Trick::Arsenal || t == Trick::Storm || t == Trick::Bell || t == Trick::Eclipse) one.at("power");         // something has to set it off
    if (t == Trick::Ghost && d.power.when != When::Fatal) one.at("power").at("when").fail("must be \"fatal\" for this trick");
    if (t == Trick::Dice && (d.power.when != When::Own || d.power.effects.size() != 3)) one.at("power").fail("must be \"own\" and have three effects for this trick");
    if (one.has("imbue")) {
      const Node gift = one.at("imbue").object();
      gift.known({"damage", "leech", "cooldown", "effects", "abilities", "size", "range", "twice"});     // the others mean nothing to a single ability
      d.imbue = true, d.gift = readStats(gift, true);
      gift.get("twice", d.twice);
      if (d.power.exists() && d.power.when != When::Cast && d.power.when != When::Spell) one.at("power").at("when").fail("must be \"cast\" or \"ability_hit\" for an item with \"imbue\"");
      if (t != Trick::None && t != Trick::Arsenal) one.at("trick").fail("can't go with \"imbue\"");
    }
    if (!one.has("stats") && !one.has("power") && !one.has("trick") && !one.has("imbue")) one.fail("needs \"stats\", a \"power\" or an \"imbue\"");
    s.items.push_back(std::move(d));
  });
  if (s.items.size() > size_t(kMostItems)) n.at("items").fail("must not hold more than " + std::to_string(kMostItems) + " items");
}
}  // namespace

bool loadCharacter(const std::string& path, CharacterDef& out, std::string& error) { folder = path.substr(0, path.find_last_of("/\\") + 1); return load(path, out, error, readCharacter); }
bool loadShop(const std::string& path, ShopDef& out, std::string& error) { return load(path, out, error, readShop); }
bool loadArena(const std::string& path, ArenaDef& out, std::string& error) { return load(path, out, error, readArena); }
}  // namespace vor
