#!/usr/bin/env python3
"""Recalculate matched ratings and document the publisher's screening boundary."""
from collections import defaultdict
import csv
import statistics
import sys

with open(sys.argv[1], newline='', encoding='utf-8') as source:
    rows = list(csv.DictReader(source))

controls = defaultdict(dict)
trials = defaultdict(dict)
for row in rows:
    match = (row['tone'], row['figure'])
    user = row['user_id']
    label = row['model_label']
    score = int(row['score'])
    trials[user, match][label] = score
    if label in ('recorded', 'anchor'):
        controls[user, label][match] = score

def eligible(user, inclusive):
    for label, bad in [('recorded', lambda x: x < 90), ('anchor', lambda x: x > 90)]:
        scores = controls[user, label].values()
        fraction = sum(map(bad, scores)) / len(scores) if scores else 0
        if fraction > .15 or (not inclusive and fraction == .15):
            return False
    return True

all_users = {user for user, _ in trials}
print(f'rows={len(rows)}, users={len(all_users)}, tones={len({row["tone"] for row in rows})}')
for title, participants in [('raw', all_users), ('README code (<15%)', {u for u in all_users if eligible(u, False)}),
                            ('README prose (<=15%)', {u for u in all_users if eligible(u, True)})]:
    print(f'{title}: participants={len(participants)}')
    for label in ('a2-lite', 'a1-standard', 'qc-v2', 'tonex', 'proxy'):
        paired = defaultdict(list)
        for (user, _), scores in trials.items():
            if user in participants and 'a2-full' in scores and label in scores:
                paired[user].append(scores['a2-full'] - scores[label])
        observer_weighted = [statistics.mean(scores) for scores in paired.values()]
        print(f'  Full minus {label}: {statistics.mean(observer_weighted):+.2f} points '
              f'({len(paired)} participants, {sum(map(len, paired.values()))} paired items)')
