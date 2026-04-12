import matplotlib.pyplot as plt

nps = [1,2,4,6,8,10,12,14,16]
times = [76.44,51.97,29.30,20.72,17.01,13.62,12.52,11.83,10.93]
base = times[0]
speedups = [base/t for t in times]

fig, ax = plt.subplots(figsize=(7,3.5))
ax.plot(nps, times, 'o-', color='#3266ad', linewidth=2, markersize=6)
ax.fill_between(nps, times, alpha=0.1, color='#3266ad')
ax.set_xlabel('number of MPI ranks (np)')
ax.set_ylabel('execution time (seconds)')
ax.set_xticks(nps)
ax.grid(axis='y', linestyle='--', alpha=0.4)
ax.spines['top'].set_visible(False)
ax.spines['right'].set_visible(False)
plt.tight_layout()
plt.savefig('time_plot.png', dpi=150, bbox_inches='tight')
plt.close()

fig, ax = plt.subplots(figsize=(7,3.5))
ax.plot(nps, speedups, 'o-', color='#c94f3a', linewidth=2, markersize=6, label='actual')
ax.plot(nps, nps, '--', color='#aaa', linewidth=1.5, label='ideal linear')
ax.set_xlabel('number of MPI ranks (np)')
ax.set_ylabel('speedup')
ax.set_xticks(nps)
ax.legend(frameon=False)
ax.grid(axis='y', linestyle='--', alpha=0.4)
ax.spines['top'].set_visible(False)
ax.spines['right'].set_visible(False)
plt.tight_layout()
plt.savefig('speedup_plot.png', dpi=150, bbox_inches='tight')
plt.close()