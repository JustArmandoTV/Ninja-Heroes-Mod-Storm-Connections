"""v58: 200 ausgedachte Spielernamen (Gamer-Tags) fuer Ninja Battles im Stil von Revolution-Bild 2 ("AIR_four-BLIZZARD").

Nutzerentscheidung (2026-12-12): "Gamer-Tags wie Bild 2". Fester Zufallskeim -> jeder Lauf ergibt dieselbe Liste.
Ausgabe: dll/nh_names_gen.h (NH_NAME_N, nh_names[]) und NAMEN_NINJA_BATTLES.txt (zum Durchsehen).
Nur ASCII-Buchstaben, Ziffern, '_', '-', '.' (die Spielschrift xcmn_font kann sie sicher), 5..17 Zeichen.
"""
import os
import random

HERE = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
N = 200
SEED = 58

# Woerter wie in Spielernamen ueblich: Englisch, Zahlen als Wort, Naturgewalten, Tiere, Ninja-Begriffe (keine Figurennamen)
ELEM = ["AIR", "FIRE", "WIND", "STORM", "THUNDER", "FROST", "BLAZE", "SHADOW", "NIGHT", "MOON", "SUN", "STAR", "SKY",
        "STONE", "IRON", "STEEL", "WATER", "WAVE", "MIST", "ASH", "EMBER", "VOID", "NOVA", "ZERO", "NEON", "CRIMSON",
        "AZURE", "SILVER", "GOLD", "OMEGA", "ALPHA", "DARK", "LIGHT", "RED", "BLUE", "BLACK", "WHITE", "GHOST"]
NUM = ["one", "two", "three", "four", "five", "six", "seven", "eight", "nine", "ten", "zero", "x"]
BEAST = ["BLIZZARD", "FALCON", "WOLF", "FOX", "TIGER", "DRAGON", "RAVEN", "HAWK", "VIPER", "COBRA", "PANTHER", "LYNX",
         "SHARK", "PHOENIX", "KRAKEN", "HYDRA", "TOAD", "SLUG", "CROW", "OWL", "BEAR", "LION", "SPIDER", "SCORPION",
         "STRIKER", "RUNNER", "HUNTER", "BLADE", "FANG", "CLAW", "STORM", "COMET", "TEMPEST", "CYCLONE", "VORTEX"]
NINJA = ["Kunai", "Shuriken", "Shinobi", "Ninja", "Ronin", "Kage", "Chakra", "Senpai", "Sensei", "Jutsu", "Scroll",
         "Katana", "Kibaku", "Rasen", "Chidori", "Sharingan", "Byakugan", "Hokage", "Genin", "Chunin", "Jonin",
         "Anbu", "Kitsune", "Tengu", "Oni", "Kami", "Ryu", "Tora", "Kumo", "Mizu", "Kaze", "Hono", "Yami", "Hikari"]
WORD = ["Silent", "Swift", "Lazy", "Mad", "Crazy", "Lucky", "Rogue", "Hidden", "Lost", "Last", "Wild", "Lone",
        "Frozen", "Burning", "Dancing", "Flying", "Sleepy", "Angry", "Happy", "Little", "Big", "Super", "Ultra",
        "Hyper", "Mega", "Pro", "Noob", "Epic", "Toxic", "Cosmic", "Mystic", "Royal", "Savage", "Clumsy", "Brave"]
THING = ["Ramen", "Dango", "Onigiri", "Tofu", "Sushi", "Mochi", "Panda", "Kitten", "Potato", "Cookie", "Noodle",
         "Pixel", "Gamer", "Player", "Fighter", "Warrior", "Legend", "Hero", "Rookie", "Master", "King", "Queen",
         "Prince", "Knight", "Samurai", "Monk", "Wizard", "Pirate", "Bandit", "Rebel"]


def cap(w):
    return w[:1].upper() + w[1:].lower()


PATTERNS = [
    lambda r: "%s_%s-%s" % (r.choice(ELEM), r.choice(NUM), r.choice(BEAST)),        # AIR_four-BLIZZARD
    lambda r: "%s%s%02d" % (cap(r.choice(WORD)), r.choice(NINJA), r.randrange(100)),  # SilentKunai07
    lambda r: "xX_%s_Xx" % r.choice(NINJA),                                            # xX_Shinobi_Xx
    lambda r: "%s_%s" % (r.choice(NINJA), r.choice(THING)),                            # Kage_Ramen
    lambda r: "%s-%s" % (r.choice(ELEM), r.choice(BEAST)),                             # NIGHT-RAVEN
    lambda r: "%s.%s" % (r.choice(WORD).lower(), r.choice(THING).lower()),             # lazy.ramen
    lambda r: "%s%s%d" % (r.choice(THING), r.choice(["Lord", "Fan", "Boy", "Girl", "Man", "Fox", "Max", "Pro"]),
                          r.choice([1, 7, 9, 13, 22, 23, 42, 64, 77, 88, 99, 100, 360, 404, 777, 1337, 2000, 2024])),
    lambda r: "%s_%s" % (cap(r.choice(WORD)), cap(r.choice(BEAST))),                   # Swift_Falcon
    lambda r: "%s%s" % (r.choice(ELEM).lower(), r.choice(NINJA)),                      # mistShinobi
    lambda r: "The%s%s" % (cap(r.choice(WORD)), cap(r.choice(THING))),                # TheLazyPanda
    lambda r: "%s_%s%d" % (r.choice(NINJA).upper(), r.choice(NUM), r.randrange(10)),   # KUNAI_four3
    lambda r: "%s-%s-%s" % (r.choice(NUM), r.choice(ELEM).lower(), r.choice(NINJA).lower()),
]


def make():
    r = random.Random(SEED)
    seen, out = set(), []
    while len(out) < N:
        name = r.choice(PATTERNS)(r)
        key = name.lower()
        if not 5 <= len(name) <= 17 or key in seen:
            continue
        seen.add(key)
        out.append(name)
    assert all(all(c.isascii() and (c.isalnum() or c in "_-.") for c in n) for n in out)
    return out


def main():
    names = make()
    h = os.path.join(HERE, "dll", "nh_names_gen.h")
    with open(h, "w", encoding="ascii", newline="\n") as f:
        f.write("/* erzeugt von tools/gen_player_names.py (v58, Keim %d) - nicht von Hand aendern */\n" % SEED)
        f.write("#define NH_NAME_N %d\n" % len(names))
        f.write("static const char *const nh_names[NH_NAME_N] = {\n")
        for i in range(0, len(names), 6):
            f.write("    " + " ".join('"%s",' % n for n in names[i:i + 6]) + "\n")
        f.write("};\n")
    with open(os.path.join(HERE, "NAMEN_NINJA_BATTLES.txt"), "w", encoding="utf-8", newline="\n") as f:
        f.write("Ninja Battles - 200 ausgedachte Spielernamen (tools/gen_player_names.py, v58)\n\n")
        for i, n in enumerate(names):
            f.write("%3d  %s\n" % (i + 1, n))
    print("ok", len(names), "Namen, laengster", max(len(n) for n in names), "Zeichen")
    print(", ".join(names[:24]))


if __name__ == "__main__":
    main()
