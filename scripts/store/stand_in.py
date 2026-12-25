"""A catalogue of the sample music on this computer that answers as the real one does."""
import json
import re
import threading
from http.server import BaseHTTPRequestHandler, ThreadingHTTPServer
from pathlib import Path

from sample_music import ALBUMS, LEADS, SONGS, album_id, around, artist_id, songs_of

DOT = {"text": " \u2022 "}
MOODS = ["Chill", "Focus", "Workout", "Party", "Sleep", "Commute", "Feel good", "Romance", "Sad", "Energy", "Gaming", "Dinner"]
GENRES = ["Pop", "Indie", "Hip-hop", "Electronic", "Jazz", "Classical", "Folk", "Rock", "Soul", "Metal", "Latin", "Ambient",
          "Country", "Reggae", "Blues", "Bollywood"]
LISTS = [("Indie for slow mornings", 4), ("New voices", 12), ("Electronic evening", 19), ("Songs for the road", 17), ("Quiet piano", 9), ("Soul kitchen", 15)]


def length(seconds):
    return f"{seconds // 60}:{seconds % 60:02d}"


class Shapes:
    def __init__(self, base):
        self.base = base

    def picture(self, a):
        return {"thumbnails": [{"url": f"{self.base}/sleeve/{a}.jpg", "width": 800, "height": 800}]}

    def thumb(self, a):
        return {"musicThumbnailRenderer": {"thumbnail": self.picture(a)}}

    @staticmethod
    def page(kind, page_id):
        return {"browseEndpoint": {"browseId": page_id, "browseEndpointContextSupportedConfigs": {
            "browseEndpointContextMusicConfig": {"pageType": f"MUSIC_PAGE_TYPE_{kind}"}}}}

    def artist(self, a):
        return {"text": ALBUMS[a][0], "navigationEndpoint": self.page("ARTIST", artist_id(a))}

    def album(self, a):
        return {"text": ALBUMS[a][1], "navigationEndpoint": self.page("ALBUM", album_id(a))}

    @staticmethod
    def columns(*texts):
        return [{"musicResponsiveListItemFlexColumnRenderer": {"text": {"runs": runs}}} for runs in texts]

    def song(self, song):
        line = [self.artist(song.artist), DOT, self.album(song.artist), DOT, {"text": length(song.seconds)}]
        return {"musicResponsiveListItemRenderer": {"playlistItemData": {"videoId": song.id}, "thumbnail": self.thumb(song.artist),
                                                    "flexColumns": self.columns([{"text": song.title}], line)}}

    def row(self, kind, page_id, title, line, a):
        return {"musicResponsiveListItemRenderer": {"navigationEndpoint": self.page(kind, page_id), "thumbnail": self.thumb(a),
                                                    "flexColumns": self.columns([{"text": title}], line)}}

    def tile(self, kind, page_id, title, line, a):
        return {"musicTwoRowItemRenderer": {"navigationEndpoint": self.page(kind, page_id), "title": {"runs": [{"text": title}]},
                                            "subtitle": {"runs": line}, "thumbnailRenderer": self.thumb(a)}}

    def album_tile(self, a):
        return self.tile("ALBUM", album_id(a), ALBUMS[a][1], [{"text": "Album"}, DOT, self.artist(a)], a)

    def list_tile(self, number):
        name, a = LISTS[number]
        return self.tile("PLAYLIST", f"VLPLsample{number}", name, [{"text": "Playlist"}, DOT, {"text": "50 songs"}], a)

    @staticmethod
    def carousel(title, items):
        return {"musicCarouselShelfRenderer": {"header": {"musicCarouselShelfBasicHeaderRenderer": {"title": {"runs": [{"text": title}]}}},
                                               "contents": items}}

    @staticmethod
    def sections(*items):
        return {"contents": {"sectionListRenderer": {"contents": list(items)}}}

    def search(self, words, only):
        words = words.lower()
        found = [s for s in SONGS if words in f"{s.title} {ALBUMS[s.artist][0]} {ALBUMS[s.artist][1]}".lower()] or SONGS[:8]
        a = found[0].artist
        songs = sorted(songs_of(a), key=lambda s: words not in s.title.lower()) + around(found[0], 15)
        if only.startswith("EgWKAQII"):
            return self.sections({"musicShelfRenderer": {"contents": [self.song(s) for s in songs]}})
        near = [a] + [s.artist for s in around(found[0], 9)]
        best = {"musicCardShelfRenderer": {"title": {"runs": [self.artist(a)]}, "subtitle": {"runs": [{"text": "Artist"}]}, "thumbnail": self.thumb(a)}}
        rows = [self.row("ALBUM", album_id(n), ALBUMS[n][1], [{"text": "Album"}, DOT, self.artist(n), DOT, {"text": str(ALBUMS[n][2])}], n) for n in near]
        rows += [self.row("ARTIST", artist_id(n), ALBUMS[n][0], [{"text": "Artist"}], n) for n in near]
        rows += [self.row("PLAYLIST", f"VLPLsample{i}", name, [{"text": "Playlist"}, DOT, {"text": "50 songs"}], n) for i, (name, n) in enumerate(LISTS)]
        return self.sections(best, {"musicShelfRenderer": {"contents": rows}})

    def browse(self, page_id):
        if page_id == "FEmusic_new_releases":
            return self.sections(self.carousel("New albums", [self.album_tile(a) for a in (12, 19, 10, 15, 2, 5, 13, 23, 17, 20, 6, 1)]))
        if page_id == "FEmusic_moods_and_genres":
            return self.sections(*[{"gridRenderer": {"header": {"gridHeaderRenderer": {"title": {"runs": [{"text": title}]}}}, "items": [
                {"musicNavigationButtonRenderer": {"buttonText": {"runs": [{"text": name}]}, "clickCommand": {"browseEndpoint": {
                    "browseId": "FEmusic_moods_and_genres_category", "params": re.sub(r"\W", "", name)}}}} for name in names]}}
                for title, names in (("Moods", MOODS), ("Genres", GENRES))])
        if page_id == "FEmusic_moods_and_genres_category":
            return self.sections(self.carousel("Playlists", [self.list_tile(i) for i in range(len(LISTS))]))
        if page_id == "FEmusic_charts":
            top = self.tile("PLAYLIST", "VLPLsample0", "Top 100 Music Videos", [{"text": "Chart"}], 4)
            choices = [{"musicFormBooleanChoice": {"opaqueToken": code, "selected": code == "ZZ"}} for code in ("ZZ", "DE", "FR", "GB", "IN", "US")]
            return self.sections(self.carousel("Charts", [top])) | {"frameworkUpdates": choices}
        if page_id.startswith("MPREb_"):
            a = int(page_id[-2:])
            head = {"musicResponsiveHeaderRenderer": {"title": {"runs": [{"text": ALBUMS[a][1]}]}, "straplineTextOne": {"runs": [self.artist(a)]},
                                                      "subtitle": {"runs": [{"text": "Album"}, DOT, {"text": str(ALBUMS[a][2])}]}, "thumbnail": self.thumb(a)}}
            more = [self.album_tile(s.artist) for s in around(songs_of(a)[0], 8)]
            return self.sections(head, {"musicShelfRenderer": {"contents": [self.song(s) for s in songs_of(a)]}}, self.carousel("Releases for you", more))
        if page_id.startswith("UC"):
            a = int(page_id[-2:])
            radio = {"buttonRenderer": {"navigationEndpoint": {"watchEndpoint": {"videoId": songs_of(a)[0].id, "playlistId": "RDsample"}}}}
            head = {"musicImmersiveHeaderRenderer": {"title": {"runs": [{"text": ALBUMS[a][0]}]}, "thumbnail": self.thumb(a), "startRadioButton": radio,
                                                     "monthlyListenerCount": {"runs": [{"text": "1.2M monthly audience"}]}}}
            near = [s.artist for s in around(songs_of(a)[0], 8)]
            return self.sections({"musicShelfRenderer": {"title": {"runs": [{"text": "Songs"}]}, "contents": [self.song(s) for s in songs_of(a)]}},
                                 self.carousel("Albums", [self.album_tile(a)] + [self.album_tile(n) for n in near[:1]]),
                                 self.carousel("Fans might also like", [self.tile("ARTIST", artist_id(n), ALBUMS[n][0], [{"text": "Artist"}], n) for n in near])) | {"header": head}
        name, a = LISTS[int(re.sub(r"\D", "", page_id) or 0)]
        head = {"musicResponsiveHeaderRenderer": {"title": {"runs": [{"text": name}]}, "subtitle": {"runs": [{"text": "Playlist"}]}, "thumbnail": self.thumb(a)}}
        return self.sections(head, {"musicPlaylistShelfRenderer": {"contents": [self.song(s) for s in LEADS + SONGS]}})

    def next(self, song_id):
        first = next((s for s in SONGS if s.id == song_id), LEADS[0])
        rows = [{"playlistPanelVideoRenderer": {"videoId": s.id, "title": {"runs": [{"text": s.title}]}, "lengthText": {"runs": [{"text": length(s.seconds)}]},
                                                "longBylineText": {"runs": [self.artist(s.artist), DOT, self.album(s.artist)]}, "thumbnail": self.picture(s.artist)}}
                for s in [first] + around(first)]
        return {"contents": {"playlistPanelRenderer": {"contents": rows}}}


def serve(sleeves):
    """Starts it on a free port and gives its address."""
    class Answers(BaseHTTPRequestHandler):
        def log_message(self, *_):
            pass

        def send(self, body, kind):
            self.send_response(200)
            self.send_header("Content-Type", kind)
            self.send_header("Content-Length", str(len(body)))
            self.end_headers()
            self.wfile.write(body)

        def do_GET(self):
            number = re.fullmatch(r"/sleeve/(\d+)\.jpg", self.path)
            self.send(Path(sleeves, f"{number[1]}.jpg").read_bytes() if number else b"", "image/jpeg")

        def do_POST(self):
            asked = json.loads(self.rfile.read(int(self.headers["Content-Length"])))
            what = self.path.split("?")[0]
            if what == "/search":
                answer = shapes.search(asked.get("query", ""), asked.get("params", ""))
            elif what == "/browse":
                answer = shapes.browse(asked.get("browseId", ""))
            elif what == "/next":
                answer = shapes.next(asked.get("videoId", ""))
            else:
                answer = {"contents": []}
            self.send(json.dumps(answer).encode(), "application/json")

    server = ThreadingHTTPServer(("127.0.0.1", 0), Answers)
    shapes = Shapes(f"http://127.0.0.1:{server.server_port}")
    threading.Thread(target=server.serve_forever, daemon=True).start()
    return shapes.base
