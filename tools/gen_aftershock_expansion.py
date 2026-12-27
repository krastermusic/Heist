"""Generate the additional factory patches. Run from any directory."""
from pathlib import Path

# Each family starts from a hand-designed factory patch. The six articulations
# vary pitch, envelope, sweep and brightness, and have separate timbre settings.
families = {
    "Kicks": [
        ((0,-28,.55,22,1900,.04,.68,.78,.12,.0003), "Sub Anchor|Sub Barrel|Sub Floor|Sub Pillar|Sub Weight|Sub Vault"),
        ((1,-23,.20,35,3800,.09,.92,.40,.18,.0002), "Club Bolt|Club Tape|Club Press|Club Pump|Club Rail|Club Cut"),
        ((2,-19,.28,44,2600,.13,1.08,.30,.34,.0004), "Acid Pin|Acid Wire|Acid Bite|Acid Spark|Acid Blade|Acid Pulse"),
        ((3,-26,.72,36,4900,.12,1.02,.58,.32,.0002), "Arena Stone|Arena Wall|Arena Lift|Arena Drop|Arena Steel|Arena Heat"),
        ((4,-25,.34,15,2300,.05,.68,.42,.06,.002), "Felt Soft|Felt Room|Felt Wood|Felt Round|Felt Warm|Felt Deep"),
    ],
    "Snares": [
        ((5,-9,.17,12,7100,1.35,.62,.08,.13,.0003), "Wire Dry|Wire Crack|Wire Lift|Wire Pop|Wire Edge|Wire Cut"),
        ((6,1,.13,5,4100,1.62,.68,.02,.28,.0002), "Steel Bolt|Steel Rim|Steel Glass|Steel Flash|Steel Plate|Steel Tick"),
        ((5,-16,.32,17,4300,1.10,.77,.13,.17,.0005), "Skin Low|Skin Wide|Skin Wood|Skin Room|Skin Press|Skin Deep"),
        ((6,4,.40,7,6100,.94,1.10,.08,.22,.0003), "Ring Copper|Ring Alloy|Ring Arc|Ring Bell|Ring Bright|Ring Long"),
        ((5,-5,.24,7,5700,1.48,.49,.05,.09,.004), "Brush Dust|Brush Silk|Brush Sweep|Brush Air|Brush Sand|Brush Soft"),
    ],
    "Hats": [
        ((7,18,.052,0,9800,1.25,.25,0,.10,.0002), "Closed Pewter|Closed Tin|Closed Wire|Closed Glass|Closed Silver|Closed Steel"),
        ((8,20,.039,0,10500,.55,.95,0,.24,.0001), "FM Pin|FM Chip|FM Needlepoint|FM Fleck|FM Point|FM Grain"),
        ((7,14,.46,0,8800,1.55,.24,0,.08,.0004), "Open Wind|Open Glass|Open Wash|Open Silver|Open Mist|Open Airflow"),
        ((7,11,.13,0,7500,1.32,.36,0,.12,.001), "Pedal Tap|Pedal Heel|Pedal Brush|Pedal Soft|Pedal Snap|Pedal Tight"),
        ((8,10,.79,0,7900,1.65,.38,0,.16,.002), "Sizzle Dark|Sizzle Dust|Sizzle Wide|Sizzle Warm|Sizzle Slow|Sizzle Tail"),
    ],
    "Toms": [
        ((13,-20,.64,20,2700,.09,.85,.28,.12,.0005), "Floor Deep|Floor Maple|Floor Hide|Floor Low|Floor Heavy|Floor Round"),
        ((13,-15,.41,27,4100,.13,.92,.20,.22,.0002), "Circuit Low|Circuit Wood|Circuit Bounce|Circuit Pulse|Circuit Snap|Circuit Long"),
        ((13,-5,.32,11,3500,.06,.72,.12,.09,.001), "Mid Hollow|Mid Cedar|Mid Round|Mid Skin|Mid Soft|Mid Dry"),
        ((13,5,.27,15,5200,.11,.91,.05,.13,.0003), "High Pop|High Maple|High Hide|High Edge|High Tick|High Bright"),
        ((14,-9,.52,39,3100,.04,1.20,.24,.28,.0002), "Synth Drop|Synth Coil|Synth Wave|Synth Knock|Synth Bend|Synth Sweep"),
    ],
    "Cymbals": [
        ((9,20,1.5,0,9200,1.18,.78,0,.15,.002), "Crash Bright|Crash Alloy|Crash Silver|Crash Glass|Crash Light|Crash Edge"),
        ((9,9,1.1,0,5100,.53,1.08,.02,.12,.0004), "Ride Dark|Ride Bronze|Ride Ping|Ride Bellwash|Ride Dry|Ride Smoke"),
        ((12,8,.73,0,3200,.08,1.15,.04,.09,.0003), "Bell Clear|Bell Copper|Bell Hollow|Bell Pin|Bell Metal|Bell Strike"),
        ((9,14,1.9,0,6800,.95,1.25,0,.34,.001), "Sheet Broken|Sheet Rust|Sheet Bend|Sheet Noise|Sheet Fold|Sheet Wide"),
        ((16,4,1.6,0,4300,1.18,.85,.04,.20,.08), "Reverse Rise|Reverse Dust|Reverse Swell|Reverse Air|Reverse Glow|Reverse Long"),
    ],
    "Shakers": [
        ((7,9,.062,0,11200,1.65,.04,0,.04,.003), "Seed Fine|Seed Dry|Seed Bright|Seed Crisp|Seed Salt|Seed Dust"),
        ((7,4,.11,0,8100,1.58,.07,0,.07,.006), "Grit Loose|Grit Wood|Grit Mid|Grit Soft|Grit Shake|Grit Brush"),
        ((7,8,.19,0,6700,1.75,.03,0,.04,.015), "Shaker Wide|Shaker Sweep|Shaker Air|Shaker Silk|Shaker Sand|Shaker Long"),
        ((7,-1,.16,0,4900,1.5,.13,.01,.11,.004), "Rattle Low|Rattle Warm|Rattle Seed|Rattle Dark|Rattle Thick|Rattle Round"),
        ((7,12,.28,0,9100,1.82,.05,0,.06,.022), "Dust Stereo|Dust Soft|Dust Drift|Dust Wide|Dust Slow|Dust Tail"),
    ],
    "Claps and percussion": [
        ((10,-1,.16,0,1750,1.51,.22,0,.22,.0006), "Clap Dry|Clap Room|Clap Wide|Clap Snap|Clap Short|Clap Air"),
        ((11,4,.038,9,3500,.18,.94,0,.24,.0002), "Rim Wood|Rim Metal|Rim Click|Rim Hard|Rim Stick|Rim Dry"),
        ((12,2,.43,0,2550,.05,.75,0,.43,.0003), "Bell Block|Bell Glass|Bell Clink|Perc Bell Hollow|Bell Brass|Bell Short"),
        ((14,-8,.30,8,1770,.20,.94,0,.36,.0006), "Hand Skin|Hand Wood|Hand Palm|Hand Low|Hand Tap|Hand Room"),
        ((17,0,.16,1,2600,.15,.86,.05,.23,.0003), "Block Hollow|Block Dry|Block Clack|Block Warm|Block Steel|Block Tick"),
    ],
    "Bass and textures": [
        ((18,-24,.72,19,1800,.01,.65,.82,.16,.002), "Bass Subcoil|Bass Pulse|Bass Round|Bass Rubber|Bass Dark|Bass Deep"),
        ((18,-19,.38,34,2800,.03,.90,.46,.32,.0004), "Bass Acid|Bass Wire|Bass Bite|Bass Fold|Bass Snap|Bass Drive"),
        ((19,-2,.47,0,6600,.35,.73,.12,.20,.06), "Texture Alloy|Texture Drift|Texture Glass|Texture Grain|Texture Fog|Texture Arc"),
        ((19,4,1.8,0,4300,.62,.94,.06,.22,.12), "Motion Slow|Motion Wave|Motion Phase|Motion Wash|Motion Rise|Motion Bloom"),
        ((19,-12,1.1,5,2100,.18,.82,.32,.27,.04), "Drone Low|Drone Coil|Drone Warm|Drone Shade|Drone Deep|Drone Tail"),
    ],
}

pitch_offsets = [0, 2, -2, 4, -4, 1]
decay_factors = [1, .72, 1.24, .87, 1.42, .58]
cut_factors = [1, 1.18, .83, 1.08, .73, 1.32]
sweep_factors = [1, .81, 1.17, .66, 1.32, .94]
noise_factors = [1, .91, 1.06, .82, 1.12, .96]
drive_offsets = [0, .04, -.03, .09, -.04, .02]
attack_factors = [1, .7, 1.4, .85, 1.8, .55]

def f(x):
    value = f"{x:.6g}"
    if "." not in value and "e" not in value:
        value += ".0"
    return value + "f"

lines = ["// Additional Aftershock factory patches. Generated by tools/gen_aftershock_expansion.py."]
for category, groups in families.items():
    lines.append(f"// {category}")
    for profile, (values, names) in enumerate(groups):
        base, pitch, decay, sweep, cutoff, noise, cloud, sub, drive, attack = values
        names = names.split("|")
        assert len(names) == 6
        for v, name in enumerate(names):
            vals = [pitch + pitch_offsets[v], decay * decay_factors[v],
                    sweep * sweep_factors[v], min(20000, cutoff * cut_factors[v]),
                    min(2, noise * noise_factors[v]), cloud * [1,.94,1.04,.89,1.07,.98][v],
                    sub * [1,.95,1.02,.88,1.08,.97][v], max(0, drive + drive_offsets[v]),
                    attack * attack_factors[v]]
            lines.append(f'AS_VARIANT("{name}", "{category}", {base}, ' +
                         ", ".join(f(x) for x in vals) + f", {v})")
out = Path(__file__).resolve().parents[1] / "src/aftershock_expansion.inc"
out.write_text("\n".join(lines) + "\n")
