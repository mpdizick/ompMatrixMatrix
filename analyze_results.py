#!/usr/bin/env python3
"""
analyze_results.py
Author: Mason Dizick (mpdizick@coastal.edu)
CSCI 473 Assignment 4 - Results Analysis (multi-run with std dev)

Reads serial, pthreads, and OpenMP timing CSVs from one OR multiple
experiment runs, averages timing values across runs, computes standard
deviation, and produces plots with error bars.

Single-run usage (original):
  python3 analyze_results.py results_123/serial_timing.csv \
                             results_123/pthreads_timing.csv \
                             results_123/omp_timing.csv

Multi-run usage (3 runs, std dev + error bars):
  python3 analyze_results.py \
      results_123/serial_timing.csv,results_124/serial_timing.csv,results_125/serial_timing.csv \
      results_123/pthreads_timing.csv,results_124/pthreads_timing.csv,results_125/pthreads_timing.csv \
      results_123/omp_timing.csv,results_124/omp_timing.csv,results_125/omp_timing.csv

Each argument is a comma-separated list of CSV paths for that implementation.
"""

import sys
import os
import pandas as pd
import numpy as np
import matplotlib.pyplot as plt
import matplotlib.ticker as ticker

COLORS  = ['#1f77b4', '#ff7f0e', '#2ca02c', '#d62728', '#9467bd', "#a99b04"]
MARKERS = ['o', 's', '^', 'D', 'v', 'P']

plt.rcParams.update({
    'font.size': 11, 'axes.titlesize': 13,
    'axes.labelsize': 12, 'legend.fontsize': 9, 'figure.dpi': 150,
})


def load_csv(path):
    df = pd.read_csv(path.strip())
    df.columns = [c.strip() for c in df.columns]
    return df


def load_and_average(csv_paths):
    dfs = [load_csv(p) for p in csv_paths]
    if len(dfs) == 1:
        df = dfs[0].copy()
        df['overall_std'] = 0.0
        df['work_std']    = 0.0
        df['io_std']      = 0.0
        return df
    combined = pd.concat(dfs, ignore_index=True)
    grouped  = combined.groupby(['P', 'N'])
    mean = grouped[['overall', 'work', 'io']].mean().reset_index()
    std  = grouped[['overall', 'work', 'io']].std(ddof=1).reset_index()
    std  = std.rename(columns={'overall': 'overall_std', 'work': 'work_std', 'io': 'io_std'})
    return mean.merge(std, on=['P', 'N'])


def compute_speedup_efficiency(serial_df, par_df):
    serial_n = serial_df[['N', 'overall', 'work', 'overall_std', 'work_std']].rename(columns={
        'overall': 's_overall', 'work': 's_work',
        'overall_std': 's_overall_std', 'work_std': 's_work_std',
    })
    m = par_df.merge(serial_n, on='N', how='left')
    m['speedup_overall']    = m['s_overall'] / m['overall']
    m['speedup_work']       = m['s_work']    / m['work']
    m['efficiency_overall'] = m['speedup_overall'] / m['P']
    m['efficiency_work']    = m['speedup_work']    / m['P']
    m['speedup_overall_std'] = m['speedup_overall'] * np.sqrt(
        (m['s_overall_std'] / m['s_overall'].replace(0, np.nan)) ** 2 +
        (m['overall_std']   / m['overall'].replace(0, np.nan))   ** 2).fillna(0)
    m['speedup_work_std'] = m['speedup_work'] * np.sqrt(
        (m['s_work_std'] / m['s_work'].replace(0, np.nan)) ** 2 +
        (m['work_std']   / m['work'].replace(0, np.nan))   ** 2).fillna(0)
    m['efficiency_overall_std'] = m['speedup_overall_std'] / m['P']
    m['efficiency_work_std']    = m['speedup_work_std']    / m['P']
    return m


def make_line_plot(ax, df, y_col, err_col, title, ylabel, p_vals, n_vals, show_errorbars):
    for i, N in enumerate(n_vals):
        sub  = df[df['N'] == N].sort_values('P')
        yerr = sub[err_col].values if (show_errorbars and err_col in df.columns
                                       and sub[err_col].sum() > 0) else None
        ax.errorbar(sub['P'], sub[y_col], yerr=yerr,
                    marker=MARKERS[i], color=COLORS[i],
                    linewidth=1.8, markersize=6,
                    capsize=3, capthick=1.2, elinewidth=1.0,
                    label=f'N={N}')
    ax.set_title(title)
    ax.set_xlabel('Number of Threads (P)')
    ax.set_ylabel(ylabel)
    ax.set_xscale('log', base=2)
    ax.set_xticks(p_vals)
    ax.get_xaxis().set_major_formatter(ticker.ScalarFormatter())
    ax.grid(True, linestyle='--', alpha=0.5)
    ax.legend(loc='best')


def save_fig(fig, outdir, name):
    path = os.path.join(outdir, name)
    fig.savefig(path, bbox_inches='tight')
    plt.close(fig)
    print(f'  Saved: {path}')


def plot_suite(df, serial_df, label, outdir, p_vals, n_vals, multi_run):
    df_e = compute_speedup_efficiency(serial_df, df)
    specs = [
        ('overall',            'overall_std',            f'{label}_overall_time',    'Overall Time',        'Time (s)'),
        ('work',               'work_std',               f'{label}_work_time',       'Work Time',           'Time (s)'),
        ('io',                 'io_std',                 f'{label}_io_time',         'I/O Time',            'Time (s)'),
        ('speedup_overall',    'speedup_overall_std',    f'{label}_speedup_overall', 'Speedup (Overall)',   'Speedup'),
        ('speedup_work',       'speedup_work_std',       f'{label}_speedup_work',    'Speedup (Work)',      'Speedup'),
        ('efficiency_overall', 'efficiency_overall_std', f'{label}_eff_overall',     'Efficiency (Overall)','Efficiency'),
        ('efficiency_work',    'efficiency_work_std',    f'{label}_eff_work',        'Efficiency (Work)',   'Efficiency'),
    ]
    for y_col, err_col, fname, title_sfx, ylabel in specs:
        fig, ax = plt.subplots(figsize=(7, 5))
        make_line_plot(ax, df_e, y_col, err_col,
                       f'{label.upper()} {title_sfx} vs. Threads',
                       ylabel, p_vals, n_vals, multi_run)
        save_fig(fig, outdir, fname + '.png')


def plot_comparison(serial_df, pth_df_e, omp_df_e, outdir, p_vals, n_vals, multi_run):
    for N in n_vals:
        fig, axes = plt.subplots(1, 3, figsize=(15, 4))
        fig.suptitle(f'Serial vs Pthreads vs OpenMP  |  N={N}', fontsize=13)
        s_row = serial_df[serial_df['N'] == N]
        p_sub = pth_df_e[pth_df_e['N'] == N].sort_values('P')
        o_sub = omp_df_e[omp_df_e['N'] == N].sort_values('P')

        for ax, (y, ystd, title, ylabel) in zip(axes, [
            ('overall',            'overall_std',            'Overall Time',    'Time (s)'),
            ('speedup_overall',    'speedup_overall_std',    'Speedup',         'Speedup'),
            ('efficiency_overall', 'efficiency_overall_std', 'Efficiency',      'Efficiency'),
        ]):
            if title == 'Overall Time':
                ax.axhline(s_row['overall'].values[0], color='black',
                           linestyle='--', linewidth=1.5, label='Serial')
            else:
                ax.plot(p_vals, p_vals if title == 'Speedup' else [1]*len(p_vals),
                        'k--', linewidth=1, label='Ideal')

            for sub, color, marker, lbl in [
                (p_sub, 'steelblue',  'o', 'Pthreads'),
                (o_sub, 'darkorange', 's', 'OpenMP'),
            ]:
                if multi_run and sub[ystd].sum() > 0:
                    ax.fill_between(sub['P'],
                                    sub[y] - sub[ystd],
                                    sub[y] + sub[ystd],
                                    alpha=0.15, color=color)
                ax.plot(sub['P'], sub[y], marker=marker,
                        color=color, linewidth=1.8, markersize=6, label=lbl)

            ax.set_title(title)
            ax.set_xlabel('Threads (P)')
            ax.set_ylabel(ylabel)
            ax.set_xscale('log', base=2)
            ax.set_xticks(p_vals)
            ax.get_xaxis().set_major_formatter(ticker.ScalarFormatter())
            ax.grid(True, linestyle='--', alpha=0.5)
            ax.legend()

        fig.tight_layout()
        save_fig(fig, outdir, f'comparison_N{N}.png')


def main():
    if len(sys.argv) != 4:
        print(f'Usage: {sys.argv[0]} <serial_csvs> <pthreads_csvs> <omp_csvs>')
        print('  Separate multiple runs with commas (no spaces).')
        print('  Example 3-run:')
        print(f'  {sys.argv[0]} r1/serial.csv,r2/serial.csv,r3/serial.csv \\')
        print(f'               r1/pthreads.csv,r2/pthreads.csv,r3/pthreads.csv \\')
        print(f'               r1/omp.csv,r2/omp.csv,r3/omp.csv')
        sys.exit(1)

    serial_paths = sys.argv[1].split(',')
    pth_paths    = sys.argv[2].split(',')
    omp_paths    = sys.argv[3].split(',')
    multi_run    = len(serial_paths) > 1

    outdir = 'plots'
    os.makedirs(outdir, exist_ok=True)

    print(f'Loading CSVs ({len(serial_paths)} run(s) per implementation)...')
    serial_df = load_and_average(serial_paths)
    pth_df    = load_and_average(pth_paths)
    omp_df    = load_and_average(omp_paths)

    if multi_run:
        print(f'  Averaging {len(serial_paths)} runs — error bars enabled (±1 std dev).')
    else:
        print('  Single run — error bars disabled.')

    n_vals = sorted(serial_df['N'].unique())
    p_vals = sorted(pth_df['P'].unique())
    print(f'  N values : {n_vals}')
    print(f'  P values : {p_vals}')

    print('\nGenerating Pthreads plots...')
    plot_suite(pth_df, serial_df, 'pthreads', outdir, p_vals, n_vals, multi_run)

    print('\nGenerating OpenMP plots...')
    plot_suite(omp_df, serial_df, 'omp', outdir, p_vals, n_vals, multi_run)

    print('\nGenerating comparison plots...')
    pth_df_e = compute_speedup_efficiency(serial_df, pth_df)
    omp_df_e = compute_speedup_efficiency(serial_df, omp_df)
    plot_comparison(serial_df, pth_df_e, omp_df_e, outdir, p_vals, n_vals, multi_run)

    print(f'\nAll plots saved to ./{outdir}/')
    if multi_run:
        print('Shaded bands on comparison plots = ±1 std dev.')

if __name__ == '__main__':
    main()
