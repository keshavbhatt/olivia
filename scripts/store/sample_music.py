"""Music that does not exist, for pictures of the app: artists, albums, songs, words and what a listener did."""
import json
import time
from dataclasses import dataclass, field

ALBUMS = [  # artist, album, year, songs; the sleeves are in the same order
    ("Mira Vale", "Low Tide Letters", 2024, ["Lantern Season", "Harbour Wall", "Salt on the Page", "Slack Water", "Every Boat Has a Name"]),
    ("Ostrava Kids", "Paper Suns", 2025, ["Paper Suns", "Tram Number Nine", "Loud Kitchen", "Concrete Garden", "Our Old Flat"]),
    ("Juno Harrow", "Violet Hours", 2026, ["Half Past Violet", "Neon Prayer", "Slow Elevator", "Someone Else's Balcony", "Ultramarine"]),
    ("Kavi Anand", "Monsoon Radio", 2023, ["Monsoon Radio", "Banyan Shade", "Two Umbrellas", "Night Ferry", "The Tea Seller"]),
    ("The Tall Pines", "Northbound", 2022, ["Northbound", "Wood Smoke", "Snowline", "Letters to Alma", "Last Light on the Ridge"]),
    ("Lolo Fey", "Sugar Static", 2026, ["Sugar Static", "Call Me on Sunday", "Glitter Tax", "Heartbeat Machine", "Pink Noise"]),
    ("Marcus Dray", "Gold Teeth", 2025, ["Gold Teeth", "Corner Store", "Eastside Weather", "Slow Hands", "No Small Talk"]),
    ("Noor and Sam", "Kite Weather", 2024, ["Kite Weather", "Bicycle Song", "Postcard from Home", "Open Windows", "Cloud Diary"]),
    ("Station Four", "Last Trains", 2021, ["Red Line Home", "Platform Two", "Mind the Moon", "Signal Failure", "Terminal"]),
    ("Ida Berg", "Stillwater", 2023, ["Stillwater", "Piano for an Empty House", "First Frost", "Rain, Slowly", "What the Lake Said"]),
    ("Rosalind Quay", "After the Fair", 2026, ["After the Fair", "Carousel in the Rain", "Ticket Stub", "Coloured Bulbs", "The Mirror Maze",
                                                "Sawdust and Sugar", "Higher Than the Church", "Caravan Lights", "One More Turn", "Sunday, Packing Up"]),
    ("Oda Lind", "Understory", 2024, ["Fernlight", "Moss and Marrow", "Green Room", "Nightjar", "Roots Go Down"]),
    ("Coral Avenue", "Glass Harbour", 2026, ["Glass Harbour", "Rooftop Pool", "City Swimmers", "Evening Edition", "Cranes at Dusk"]),
    ("Ines Calder", "Slow Orbit", 2025, ["Slow Orbit", "Ground Control Lullaby", "Perigee", "Dust and Ice", "Satellite Garden"]),
    ("Night Tram", "Velvet Static", 2024, ["Velvet Static", "Window Seat", "Rain on Line Six", "Sleepless District", "Blue Receipt"]),
    ("Asha Rowe", "Marigold", 2026, ["Marigold", "Sunday Best", "Honey in the Horn", "My Mother's Garden", "Golden Rule"]),
    ("The Paper Lions", "Cassette Summer", 2023, ["Cassette Summer", "Side B", "Backseat Atlas", "Rewind Me", "Boardwalk"]),
    ("Nico Vance", "Blue Hour", 2025, ["Blue Hour Drive", "Mile Marker", "Radio Silence", "Headlights", "Motel Moon"]),
    ("Hollow Birch", "Cinder and Snow", 2022, ["Cinder and Snow", "Bare Branches", "Foxglove", "The Long Thaw", "Ember Days"]),
    ("Pixel Orchard", "Daydream Engine", 2026, ["Daydream Engine", "Bonus Level", "Tiny Planets", "Save Point", "Pocket Sunrise"]),
    ("Lena Okoro", "Rosewater", 2025, ["Rosewater", "Soft Landing", "Tell It Gently", "Silk and Smoke", "Morning, Love"]),
    ("Dune Parade", "Copper Sky", 2024, ["Copper Sky", "Caravanserai", "Heat Haze", "The Well", "Long Shadows"]),
    ("Selma Fitch", "Paper Moth", 2023, ["Paper Moth", "Attic Window", "Dust Waltz", "Candle End", "Velvet Drawer"]),
    ("Big Umbrella", "Two Left Shoes", 2025, ["Two Left Shoes", "Brass Monkey Tuesday", "Dance Floor Lawyer", "Bus Stop Boogie", "Sorry About Your Feet"]),
]

LYRICS = """[00:06.0]The gates are down, the music's packed away
[00:12.0]A paper crown goes rolling through the grey
[00:18.0]And you said, stay until the lights go blue
[00:24.0]I had one ticket left, I gave it to you
[00:31.0]After the fair, when the wheel stands still
[00:37.0]There's a little of the summer burning on the hill
[00:43.0]Hold on to me, there is gold in the air
[00:49.0]Nobody goes home the same after the fair
[00:57.0]The caravans are humming down the lane
[01:03.0]Your sugar hands, your coat that smelled of rain
[01:09.0]We counted bulbs until we lost the count
[01:15.0]And every one was worth the whole amount
[01:22.0]After the fair, when the wheel stands still
[01:28.0]There's a little of the summer burning on the hill
[01:34.0]Hold on to me, there is gold in the air
[01:40.0]Nobody goes home the same after the fair"""


@dataclass
class Song:
    id: str
    title: str
    artist: int
    seconds: int
    names: list = field(default_factory=list)


def _songs():
    songs, number = [], 0
    for a, (_, _, _, titles) in enumerate(ALBUMS):
        for title in titles:
            songs.append(Song(f"olvSmpl{number:04d}", title, a, 158 + (number * 53) % 131))
            number += 1
    return songs


SONGS = _songs()
BY_TITLE = {song.title: song for song in SONGS}
# The first song of each album, in an order whose sleeves look well side by side.
LEADS = [BY_TITLE[ALBUMS[a][3][0]] for a in (12, 1, 13, 15, 17, 5, 11, 20, 18, 19, 0, 23, 2, 7, 21, 22, 4, 6, 14, 3, 16, 8, 9, 10)]


def songs_of(artist):
    return [song for song in SONGS if song.artist == artist]


def album_id(a):
    return f"MPREb_sample{a:02d}"


def artist_id(a):
    return f"UCsample{a:02d}"


def around(song, n=40):
    """Songs that go with one, a different artist each time."""
    start = LEADS.index(next(lead for lead in LEADS if lead.artist == song.artist))
    order = [LEADS[(start + 1 + i * 5) % len(LEADS)] for i in range(len(LEADS))]
    rounds = [songs_of(lead.artist)[k] for k in range(5) for lead in order]
    return [one for one in rounds if one.artist != song.artist][:n]


def seed(db, cover):
    """Fills a library that the app has just made. `cover(artist)` is a picture's address."""
    now = int(time.time())
    ms = 1000  # the library counts in thousandths
    db.executescript("DELETE FROM likes; DELETE FROM plays; DELETE FROM lists; DELETE FROM queue; DELETE FROM state;"
                     "DELETE FROM playlists; DELETE FROM playlist_songs; DELETE FROM folders; DELETE FROM lyrics; DELETE FROM liked_pages;")
    for song in SONGS:
        name, album, _, _ = ALBUMS[song.artist]
        db.execute("INSERT OR REPLACE INTO songs VALUES (?,?,?,?,?,?,?,0)",
                   (song.id, song.title, json.dumps([{"name": name, "id": artist_id(song.artist)}]), album,
                    album_id(song.artist), song.seconds, cover(song.artist)))
        db.execute("INSERT OR REPLACE INTO lyrics VALUES (?,?,?,?,0)",
                   (song.id, 1 if song.title == "After the Fair" else 2, LYRICS if song.title == "After the Fair" else "", now))
    for i, lead in enumerate(LEADS + [songs_of(a)[2] for a in range(0, 24, 2)]):
        db.execute("INSERT INTO likes VALUES (?,?)", (lead.id, (now - 5000 - i * 70000) * ms))
    _seed_plays(db, now)
    seeds = {"because": "Carousel in the Rain", "mix 0": "Half Past Violet", "mix 1": "Stillwater", "mix 2": "Sugar Static",
             "mix 3": "Gold Teeth", "mix 4": "Northbound", "mix 5": "Marigold", "mix 6": "Slow Orbit", "mix 7": "Blue Hour Drive"}
    for name, title in seeds.items():
        first = BY_TITLE[title]
        for place, song in enumerate([first] + around(first, 24)):
            db.execute("INSERT INTO lists VALUES (?,?,?,?)", (name, now * ms, place, song.id))
    _seed_playlists(db)


def _seed_plays(db, now):
    order = LEADS[::-1]
    for i, song in enumerate(order):  # the latest first
        db.execute("INSERT INTO plays VALUES (?,?,?)", (song.id, (now - 1200 - i * 260) * 1000, song.seconds * 1000))
    for day in range(1, 350):
        for n in range(5 + (day * 7) % 9):
            pick = order[min((day * 13 + n * 29) % 24, (day * 5 + n * 17) % 24)]
            song = songs_of(pick.artist)[(day + n * n) % 7 % 5]
            hour = (8, 9, 13, 18, 20, 21, 21, 22)[(day + n * 3) % 8]
            db.execute("INSERT INTO plays VALUES (?,?,?)", (song.id, (now - now % 86400 - day * 86400 + hour * 3600 + n * 240) * 1000, song.seconds * 1000))


def _seed_playlists(db):
    lists = [("Sunday kitchen", (15, 20, 7, 3), 34), ("Long drive", (17, 21, 16, 4), 41), ("Rainy window", (14, 9, 22, 0), 26),
             ("Run faster", (5, 19, 1, 23), 30), ("Work, quietly", (11, 9, 13, 0), 52), ("Friday, loud", (6, 23, 12, 5), 38),
             ("For Alma", (18, 10, 2, 20), 19), ("Learn on guitar", (4, 0, 18, 7), 12)]
    for number, (name, heads, count) in enumerate(lists, 1):
        db.execute("INSERT INTO playlists VALUES (?,?,0,?,'','',0)", (number, name, 1 if number <= 2 else 0))
        rounds = [songs_of(a)[k] for k in range(5) for a in heads] + [s for s in around(songs_of(heads[0])[0], 90) if s.artist not in heads]
        for place, song in enumerate(rounds[:count]):
            db.execute("INSERT INTO playlist_songs VALUES (?,?,?)", (number, place, song.id))


def seed_queue(db, playing, second, name=""):
    """What plays when the app opens, and where in the song."""
    db.execute("DELETE FROM queue")
    db.execute("DELETE FROM state WHERE name IN ('position', 'listName')")
    db.execute("INSERT INTO queue VALUES ('current', 0, ?)", (playing.id,))
    db.execute("INSERT INTO queue VALUES ('chosen', 0, ?)", (playing.id,))
    for place, song in enumerate(around(playing, 20)):
        db.execute("INSERT INTO queue VALUES ('picked', ?, ?)", (place, song.id))
    db.execute("INSERT INTO state VALUES ('position', ?)", (str(second * 1000),))
