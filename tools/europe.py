#!/usr/bin/env python3
"""The European side: market prices, recruiting, taxes, founding fathers.  A Python reference to be ported to C.  Every rule is tagged KNOWN (game tables, Pedia and
message text, or verified against the saves) or ASSUMED / PLACEHOLDER (to be corrected).  Data from build/rules.json (tools/rules.py).

What is not here because the game files do not say: the market price-change formula, the immigration (crosses needed) schedule, the Crown's tax-change schedule, the
founding fathers' costs, how long a voyage takes.  See docs/RULES.md."""
import json
import struct
from pathlib import Path

ROOT = Path(__file__).resolve().parent.parent
RULES = json.loads((ROOT / 'build/rules.json').read_text())

GOODS = ['food', 'sugar', 'tobacco', 'cotton', 'furs', 'lumber', 'ore', 'silver', 'horses', 'rum', 'cigars', 'cloth', 'coats', 'trade goods', 'tools', 'muskets']

# --- the cargo table, @CARGO: name, n0 .. n8 (rules.json keeps them as col1..col9 per row) ---
CARGO = []
for row in RULES['CARGO'][:16]:
    vals = [v for k, v in row.items() if k != 'name']
    CARGO.append(dict(name=row['name'], n=vals))
# KNOWN (observed across all saves and powers: the price byte never exceeds it, and reaches it for sugar, tobacco, cotton, furs, ore, silver, tools, rum, cigars, cloth):
MAX_PRICE = [c['n'][3] for c in CARGO]
# KNOWN (the two saves at the start of a game have exactly these 'market balance' values for 12 of the 16 goods; the other four are the colonial goods the player has since
# sold, which pushed their balance further negative):
INITIAL_BALANCE = [c['n'][7] for c in CARGO]
# KNOWN: the goods with n8 == 1 are the eight colonial export goods (sugar, tobacco, cotton, furs, rum, cigars, cloth, coats), silver has 2.  What the flag means is not known.
EXPORT_FLAG = [c['n'][8] for c in CARGO]

# --- recruiting: KNOWN, the price of a specialist at the docks, -1 = not for sale (NamesENG @JOB last column; Pedia agrees: prices 600-2000) ---
EXPERT_PRICE = {row['name']: row['price'] for row in RULES['JOB']}
# KNOWN: price of a colonist by class (NamesENG @CLASS)
CLASS_PRICE = {row['name']: row['price'] for row in RULES['CLASS']}

# --- buildings: KNOWN (message UPKEEP: "we cannot afford the upkeep on all our buildings... colonists in the buildings will produce at half efficiency") that the last column of
# the building table is the gold upkeep per turn (0, 5, 10, 15, 20) ---
UPKEEP = {row['name'] + f'#{i}': row['upkeep'] for i, row in enumerate(RULES['BUILDING'])}
UNPAID_UPKEEP_EFFICIENCY = 0.5   # KNOWN: half efficiency

# --- founding fathers: KNOWN effects stated in the Pedia (effect, amount) ---
FATHERS = [f[0] for f in RULES['FATHERS']]
FATHER_EFFECTS = {
    'Adam Smith': ('factory output 1.5 per unit of raw material; lets factory-level buildings (textile mill, cigar factory, rum factory, fur factory, iron works) be built', 1.5),
    'Ferdinand Magellan': ('naval movement +1; voyage from the west map edge to Europe shortened', 1),
    'Henry Hudson': ('fur trapper output +100%', 2.0),
    'Sieur De La Salle': ('every colony gets a stockade when its population reaches 3', 3),
    'Francis Drake': ('privateer combat strength +50%', 1.5),
    'Thomas Jefferson': ('statesmen make 50% more liberty bells', 1.5),
    'Pocahontas': ('native tension reduced to content; alarm generated half as fast', 0.5),
    'Simon Bolivar': ('Sons of Liberty membership +20% in all colonies', 20),
    'William Penn': ('cross production +50% in all colonies', 1.5),
}
# KNOWN (messages REBELMAJORITY, REBELUNANIMOUS, REBELUP): colonies with at least 50% Sons of Liberty give +1 to every colonist's base production, 100% give +2
REBEL_BONUS = [(100, 2), (50, 1)]


def rebel_bonus(sons_of_liberty_percent):
    for threshold, bonus in REBEL_BONUS:
        if sons_of_liberty_percent >= threshold:
            return bonus
    return 0


# --- the market state in a save (Format.md: each power's 316-byte block ends with a 240-byte market block at 0x4C) ---
def read_power(block):
    """a power's block (316 bytes) as a dict.  KNOWN: gold is the u32 at 0x2A (plausible values 6,501 ... 25,511 in the mid-game saves), prices are the 16 bytes at 0x4C and
    the market balance the 16 signed words after them (initial values equal the table; they drift with trading).  PROBABLE, not verified: byte 0x19 is the Sons of Liberty
    percentage (16, 22, 27, 75, 100 ... through the saves) and byte 0x32 the tax rate (34-56; the Amiga screenshot shows 'Tax: 35')."""
    return dict(
        gold=struct.unpack_from('<I', block, 0x2A)[0],
        price=list(block[0x4C:0x4C + 16]),
        balance=list(struct.unpack_from('<16h', block, 0x4C + 16)),
        sons_of_liberty=block[0x19],
        tax=block[0x32])


def sale_proceeds(price, quantity, tax_percent):
    """gold received for selling `quantity` of a good at `price` with the Crown's tax.  ASSUMED (PC game): the tax is taken off the sale."""
    gross = price * quantity
    return gross - gross * tax_percent // 100
