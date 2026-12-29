#!/usr/bin/env python3
"""Writes tools/map/map.json, the list of all items in the original, from the rules in
original.py and the ranges below. check.py then tests it."""
import json
import os

import original as o

HERE = os.path.dirname(os.path.abspath(__file__))
items = []


def file_item(name, kind, offset, length, note):
    items.append({'id': name, 'kind': kind, 'pieces': [{'file': 1, 'offset': offset, 'length': length}], 'used_by': note})


def item(name, kind, first, last, note, **more):
    """`first` to `last` are addresses of the running game."""
    items.append(dict({'id': name, 'kind': kind, 'address': '0x%04X' % first,
                       'pieces': [{'file': 1, 'offset': o.place(first), 'length': last - first + 1}], 'used_by': note}, **more))


CODE = [  # name, first, last
    ('start', 0x8000, 0x8022), ('interrupt', 0x8023, 0x802C), ('controls', 0x802D, 0x8064), ('controls_keys', 0x8081, 0x80B2),
    ('cheat', 0x80BB, 0x80CC), ('key', 0x80CD, 0x8112), ('delay', 0x8113, 0x811F), ('limits', 0x8120, 0x8143),
    ('clear_scroll', 0x8144, 0x8152), ('show', 0x8153, 0x81C3), ('edges', 0x8220, 0x8289), ('floor', 0x828A, 0x847B),
    ('scroll', 0x847C, 0x84E8), ('thing', 0x84E9, 0x85DC), ('ball', 0x86E2, 0x8749), ('shadow', 0x8764, 0x87D0),
    ('plot2', 0x87D1, 0x8800), ('plot2_unused', 0x8801, 0x8809), ('plot3', 0x880A, 0x8836), ('plot4', 0x8837, 0x8873),
    ('plot_shadow', 0x8874, 0x88B7), ('project', 0x8938, 0x8994), ('address', 0x8995, 0x89D6), ('ball_start', 0x8A13, 0x8A4E),
    ('steer', 0x8A50, 0x8AB2), ('bounce_step', 0x8AB3, 0x8AC6), ('next_place', 0x8AC7, 0x8AFA), ('bounce', 0x8AFB, 0x8B42),
    ('unstick', 0x8B43, 0x8B7B), ('ball_moves', 0x8B7C, 0x8BEE), ('print', 0x8BEF, 0x8C65), ('print_big', 0x8C92, 0x8CD6),
    ('print_number', 0x8CDE, 0x8D4A), ('clear', 0x8D4B, 0x8D70), ('logo', 0x8D74, 0x8D8E), ('title', 0x8D8F, 0x8DB0),
    ('title_loop', 0x8DB7, 0x8E4E), ('level_screen', 0x8EDD, 0x8F3F), ('over_screen', 0x8F40, 0x8FA3), ('scores_show', 0x8FC2, 0x8FF2),
    ('scores_insert', 0x8FFB, 0x905C), ('enter_name', 0x9061, 0x9106), ('pause', 0x9107, 0x911E), ('panel', 0x9278, 0x929D),
    ('clock_down', 0x929E, 0x92B9), ('clock_bonus', 0x92BA, 0x92CC), ('score_add', 0x92CD, 0x930E), ('bonus', 0x930F, 0x933B),
    ('count_up', 0x933D, 0x93BC), ('clock_set', 0x93CD, 0x93DE), ('segments_near', 0x93EF, 0x943A), ('level_restore', 0x943B, 0x9461),
    ('level_begin', 0x9462, 0x94EB), ('movers', 0x94EC, 0x953A), ('scene', 0x953B, 0x95B4), ('ball_order', 0x95C9, 0x961E),
    ('scene_list', 0x9620, 0x96D3), ('reach', 0x97DF, 0x982B), ('squares', 0x9838, 0x9854), ('touching', 0x9855, 0x987A),
    ('at_end', 0x987B, 0x98A1), ('touches', 0x98A2, 0x98EF), ('go_until_touch', 0x98F0, 0x99DE), ('fractions_add', 0x9A5F, 0x9A80),
    ('touch_all', 0x9A81, 0x9AAA), ('touch', 0x9AAF, 0x9AE3), ('touch_kinds', 0x9AFE, 0x9BF5), ('flames_on', 0x9C03, 0x9C24),
    ('posts', 0x9C95, 0x9CC3), ('posts_draw', 0x9CC5, 0x9D29), ('reveal', 0x9D51, 0x9DED), ('sounds_reset', 0x9E06, 0x9E15),
    ('sound_causes', 0x9E63, 0x9EB0), ('sound_choose', 0x9EB1, 0x9F1C), ('sound_make', 0x9F1D, 0x9F87), ('sound_step', 0x9FAC, 0x9FE5),
    ('drum', 0x9FEA, 0xA01E), ('tune_play', 0xA01F, 0xA081), ('main', 0xA083, 0xA1F7),
]
DATA = [  # group/name, kind, first, last, what
    ('text/tune', 'tune', 0x5B00, 0x5BC4, 'tune_play'), ('floor/reversed', 'table', 0x5C00, 0x5CFF, 'nothing in the code'),
    ('floor/lines_at', 'table', 0x5D00, 0x5DFF, 'show, clear'), ('text/font', 'font', 0x5E00, 0x60FF, 'print'),
    ('levels/heads', 'table', 0x6100, 0x6168, 'level_begin'), ('levels/things', 'levels', 0x6169, 0x69FF, 'scene_list'),
    ('floor/speeds', 'table', 0x6A00, 0x6BFF, 'scroll'), ('floor/rows', 'floor', 0x6C00, 0x7FFF, 'floor'),
    ('rules/keys', 'table', 0x8065, 0x8080, 'controls'), ('rules/cheat_keys', 'table', 0x80B3, 0x80BA, 'cheat'),
    ('floor/edge', 'bitmap', 0x81C4, 0x8203, 'edges'), ('floor/edge_at', 'table', 0x8204, 0x821F, 'edges'),
    ('ball/repeats', 'table', 0x85DD, 0x8676, 'ball'), ('ball/lines', 'table', 0x8677, 0x8694, 'ball'),
    ('ball/sizes', 'table', 0x8695, 0x86CE, 'ball, shadow'), ('ball/shadow_rows', 'table', 0x86CF, 0x86E0, 'shadow'),
    ('ball/burst', 'state', 0x86E1, 0x86E1, 'main'), ('ball/shadow_less', 'table', 0x874A, 0x8763, 'shadow'),
    ('scene/nearer', 'table', 0x88B8, 0x8937, 'project'), ('rules/bounce', 'table', 0x89D7, 0x8A12, 'bounce_step'),
    ('rules/no_control', 'state', 0x8A4F, 0x8A4F, 'steer'), ('text/big_digits', 'table', 0x8C66, 0x8C91, 'print_big'),
    ('text/number', 'state', 0x8CD7, 0x8CDD, 'print_number'), ('text/title_state', 'state', 0x8D71, 0x8D73, 'title'),
    ('text/choose_keys', 'table', 0x8DB1, 0x8DB6, 'title_loop'), ('text/names', 'texts', 0x8E4F, 0x8EDC, 'level_screen'),
    ('text/scores', 'table', 0x8FA4, 0x8FC1, 'scores_show'), ('text/new_score', 'state', 0x8FF3, 0x8FFA, 'scores_insert'),
    ('text/name_state', 'state', 0x905D, 0x9060, 'enter_name'), ('text/strings', 'texts', 0x911F, 0x9256, 'print'),
    ('text/panel', 'table', 0x9257, 0x9265, 'panel'), ('rules/counters', 'state', 0x9266, 0x9277, 'panel'),
    ('rules/clock_count', 'state', 0x933C, 0x933C, 'count_up'), ('rules/clocks', 'table', 0x93BD, 0x93CC, 'clock_set'),
    ('levels/empty', 'table', 0x93DF, 0x93EE, 'segments_near'), ('scene/order', 'table', 0x95B5, 0x95C8, 'ball_order'),
    ('scene/segment', 'state', 0x961F, 0x961F, 'scene_list'), ('rules/reach', 'table', 0x96D4, 0x97DE, 'reach'),
    ('rules/squares', 'table', 0x982C, 0x9837, 'squares'), ('rules/fractions', 'table', 0x99DF, 0x9A5E, 'go_until_touch'),
    ('rules/sides', 'table', 0x9AAB, 0x9AAE, 'touch'), ('rules/touch_at', 'table', 0x9AE4, 0x9AFD, 'touch'),
    ('rules/flames', 'table', 0x9BF6, 0x9C02, 'flames_on'), ('posts/near', 'post', 0x9C25, 0x9C4C, 'posts'),
    ('posts/room', 'state', 0x9C4D, 0x9C74, 'posts'), ('posts/near_repeats', 'table', 0x9C75, 0x9C79, 'posts_draw'),
    ('posts/far', 'post', 0x9C7A, 0x9C91, 'posts'), ('posts/far_repeats', 'table', 0x9C92, 0x9C94, 'posts_draw'),
    ('posts/which', 'state', 0x9CC4, 0x9CC4, 'posts_draw'), ('scene/reveal', 'state', 0x9D2A, 0x9D50, 'reveal'),
    ('levels/colours', 'table', 0x9DEE, 0x9E05, 'reveal'), ('sound/causes', 'table', 0x9E16, 0x9E25, 'sound_choose'),
    ('sound/notes', 'sounds', 0x9E26, 0x9E62, 'sound_step'), ('sound/pitches', 'table', 0x9F88, 0x9FAB, 'sound_make'),
    ('sound/tune_state', 'state', 0x9FE6, 0x9FE9, 'tune_play'), ('text/first_level', 'state', 0xA082, 0xA082, 'title_loop'),
    ('things/shapes', 'table', 0xA200, 0xA49F, 'thing'), ('things/kinds', 'table', 0xE600, 0xE669, 'thing'),
]


def main():
    for name, at, n, what in (('basic', 0, 21, 'header'), ('screen', 101, 21, 'header'), ('program', 7038, 21, 'header')):
        file_item('tape/' + name, 'header', at, n, what)
    file_item('tape/loader', 'basic', 24, 76, 'BASIC')
    for name, at in (('loader', 21), ('screen', 122), ('program', 7059)):
        file_item('tape/%s_start' % name, 'tape', at, 3, 'length and flag byte')
    for name, at in (('loader', 100), ('screen', 7037), ('program', 45992)):
        file_item('tape/%s_sum' % name, 'tape', at, 1, 'checksum')
    file_item('loading/screen', 'screen', 125, 6912, 'the loader')
    file_item('panel/unpacker', 'code', 7062, 157, 'the loader')
    _, new, flags, top = o.unpack_panel()
    for name, (a, b) in (('new', new), ('flags', flags), ('top', top)):
        file_item('panel/' + name, 'packed', a, b - a, 'panel/unpacker')
    file_item('tape/mover', 'code', 45974, 18, 'moves the game to 0x5B00')

    for name, a, b in CODE:
        item('code/' + name, 'code', a, b, 'the code')
    for name, kind, a, b, what in DATA:
        item(name, kind, a, b, what)

    # the pictures, each part once
    used, shapes = {}, {}
    for n in range(o.THING_COUNT):
        p = o.THINGS + 7 * n
        item('things/%02x' % n, 'thing', p, p + 6, 'thing', other=o.has_other(n))
        repeat, count, shape = o.word(p + 4), o.byte(p), o.byte(p + 6)
        used[repeat] = max(used.get(repeat, 0), count)
        for s in (shape, shape + 1) if o.has_other(n) else (shape,):
            shapes[s] = count
    for s, count in sorted(shapes.items()):
        for shift in range(8):
            e = 0xA200 + 24 * s + 3 * shift
            a = 0xA4A0 + o.word(e)
            item('shapes/%02x_%d' % (s, shift), 'lines', a, a + count * o.byte(e + 2) * 2 - 1, 'thing',
                 width_bytes=o.byte(e + 2), masked=True)
    for a, n in sorted(used.items()):
        item('repeats/%04x' % a, 'table', a, a + n - 1, 'thing')
    item('balls/offsets', 'table', 0xE000, 0xE047, 'ball, shadow')
    for n in range(o.BALLS):
        got = []
        o.ball(n, got)
        a, size = got[2]
        item('balls/%02d' % (n + 5), 'lines', a, a + size - 1, 'ball', width_bytes=2 if n < 12 else 4, masked=True)
        got = []
        o.shadow(n, got)
        a, size = got[1]
        item('shadows/%02d' % (n + 5), 'lines', a, a + size - 1, 'shadow', width_bytes=2 if n < 12 else 4)
    items.sort(key=lambda i: i['pieces'][0]['offset'])
    with open(os.path.join(HERE, 'map.json'), 'w') as f:
        f.write('[\n' + ',\n'.join(json.dumps(i) for i in items) + '\n]\n')
    print(len(items), 'items')


if __name__ == '__main__':
    main()
