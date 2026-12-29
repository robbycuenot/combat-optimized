"""Plays the finished film from drives of different speeds, with the reading order of src/port/film/film_play.c, and says when it goes on with
30 pictures per second and how long the film's own pictures had to wait:  drive.py intro.film"""
import struct
import sys

PICTURES = 481  # in each of the two tracks: the film's own, and the ones between them
PIECE = 1 << 18  # one read
ROOM = 7680 << 10  # bytes read ahead for each track
SLOW = 20  # MB/s; below that only the first track is read once the film starts
STEPS = 16  # of the simulation for each refresh of the screen, 60 per second


def picture_sizes(path):
    """for both tracks the bytes of each picture"""
    with open(path, 'rb') as f:
        head = struct.unpack('<9I', f.read(36))  # film_format.h: struct film_file_head
        starts, ends = head[3:5], head[7:9]
        tracks = []
        for start, end in zip(starts, ends):
            at, sizes = start, []
            for _ in range(PICTURES):
                f.seek(at)
                sizes.append(4 + struct.unpack('<I', f.read(4))[0])
                at += sizes[-1]
            assert abs(at - end) <= PIECE, (at, end)
            tracks.append(sizes)
    return tracks


def play(sizes, mb):
    total = [sum(t) for t in sizes]
    read, used, shown = [0, 0], [0, 0], [-1, -1]
    tracks = 2
    missed = 0  # pictures of the second track that were not there in time
    started = False
    slow_from = None
    reading, left = None, 0
    waited = in_a_row = longest = 0
    for step in range(2 * PICTURES * STEPS):
        # the drive
        budget = mb * 1e6 / (60 * STEPS)
        while budget > 0:
            if reading is None:
                ahead = [read[k] - used[k] for k in (0, 1)]
                if not started and min(ahead) >= ROOM // 2:
                    started = True
                    if mb < SLOW:
                        tracks, slow_from = 1, 'start'
                possible = [k for k in range(tracks) if read[k] < total[k] and ahead[k] + PIECE <= ROOM]
                if not possible:
                    break
                reading = min(possible, key=lambda k: ahead[k])
                if started and tracks == 2 and 0 in possible and ahead[0] < ROOM // 2:
                    reading = 0  # the film's own pictures come first
                left = PIECE
            part = min(budget, left)
            left -= part
            budget -= part
            if left <= 0:
                read[reading] += PIECE
                reading = None
        # the screen
        if step % STEPS:
            continue
        refresh = step // STEPS
        picture = refresh // 2
        for k in (0, 1) if refresh & 1 and tracks == 2 else (0,):
            while shown[k] < picture:
                size = sizes[k][shown[k] + 1]
                if used[k] + size > read[k]:
                    if k == 1:
                        missed += 1
                        if missed == 3:
                            tracks, slow_from = 1, picture
                    break
                used[k] += size
                shown[k] += 1
        in_a_row = in_a_row + 1 if shown[0] < picture else 0
        waited += in_a_row > 0
        longest = max(longest, in_a_row)
    return '30 per second from picture %-5s refreshes waited %3d, at most %3d in a row' % (slow_from, waited, longest)


sizes = picture_sizes(sys.argv[1])
for mb in (8, 9, 10, 11, 12, 13, 14, 15, 17, 19, 20, 21, 22, 24, 26, 28, 40, 90):
    print('%2d MB/s ' % mb, play(sizes, mb))
