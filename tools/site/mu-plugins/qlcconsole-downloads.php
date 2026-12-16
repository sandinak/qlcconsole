<?php
/*
 * Plugin Name: qlcconsole downloads
 * Description: A Dashboard box with the app's downloads from GitHub releases, by platform and by release, and how many came in over the last 7 and 30 days. Installed by tools/site/load.py; edit it in the repo, not here.
 *
 * GitHub only keeps a running total per file, so a daily snapshot of the
 * totals (the option qlcconsole_downloads_daily) is what the 7- and 30-day
 * numbers come from: they start once the snapshots do. The release list is
 * asked for at most once an hour (unauthenticated, well inside GitHub's
 * limit) and only from this server, never from a visitor's browser.
 * SHA256SUMS isn't counted. Each release's own check after publishing
 * downloads its DMG once, so a release's count includes that one.
 */

if (!defined('ABSPATH')) {
    exit;
}

const QCD_REPO = 'sandinak/qlcconsole';
const QCD_OPTION = 'qlcconsole_downloads_daily';

/* Which platform a release file is for, from its name. */
function qcd_platform($name)
{
    $n = strtolower($name);
    if (substr($n, -4) === '.dmg') return 'macOS';
    if (substr($n, -4) === '.exe' || substr($n, -4) === '.msi') return 'Windows';
    if (strpos($n, 'arm64') !== false && (substr($n, -4) === '.deb' || strpos($n, 'linux-arm64') !== false)) return 'Raspberry Pi';
    if (substr($n, -9) === '.appimage' || substr($n, -4) === '.deb' || substr($n, -7) === '.tar.gz') return 'Linux';
    return null;
}

/* The releases, with downloads per file; cached an hour. null if GitHub
   didn't answer and nothing is cached. */
function qcd_releases()
{
    $cached = get_transient('qcd_releases');
    if ($cached !== false) {
        return $cached;
    }
    $out = array();
    for ($page = 1; $page <= 5; $page++) {
        $r = wp_remote_get('https://api.github.com/repos/' . QCD_REPO . '/releases?per_page=100&page=' . $page, array(
            'timeout' => 10,
            'headers' => array('Accept' => 'application/vnd.github+json', 'User-Agent' => 'qlcconsole.org'),
        ));
        if (is_wp_error($r) || wp_remote_retrieve_response_code($r) !== 200) {
            return $out ? $out : null;
        }
        $list = json_decode(wp_remote_retrieve_body($r), true);
        if (!is_array($list) || !$list) {
            break;
        }
        foreach ($list as $rel) {
            if (!empty($rel['draft'])) continue;
            $files = array();
            foreach ((array) $rel['assets'] as $a) {
                $p = qcd_platform($a['name']);
                if ($p !== null) $files[] = array('platform' => $p, 'count' => (int) $a['download_count']);
            }
            $out[] = array(
                'tag' => (string) $rel['tag_name'],
                'date' => substr((string) $rel['published_at'], 0, 10),
                'pre' => !empty($rel['prerelease']),
                'files' => $files,
            );
        }
        if (count($list) < 100) break;
    }
    set_transient('qcd_releases', $out, HOUR_IN_SECONDS);
    return $out;
}

function qcd_total($releases)
{
    $t = 0;
    foreach ($releases as $rel) foreach ($rel['files'] as $f) $t += $f['count'];
    return $t;
}

/* Today's total into the daily snapshots (kept two years). */
function qcd_snapshot()
{
    $rels = qcd_releases();
    if ($rels === null) return;
    $days = get_option(QCD_OPTION, array());
    if (!is_array($days)) $days = array();
    $days[wp_date('Y-m-d')] = qcd_total($rels);
    ksort($days);
    $days = array_slice($days, -730, null, true);
    update_option(QCD_OPTION, $days, false);
}

add_action('qcd_daily', 'qcd_snapshot');
add_action('init', function () {
    if (!wp_next_scheduled('qcd_daily')) {
        wp_schedule_event(time() + 60, 'daily', 'qcd_daily');
    }
});

/* Downloads since $n days ago, from the snapshots; null until there is one
   that old. */
function qcd_since($days, $total, $n)
{
    $cut = wp_date('Y-m-d', time() - $n * DAY_IN_SECONDS);
    $base = null;
    foreach ($days as $d => $v) {
        if ($d <= $cut) $base = $v;
    }
    return $base === null ? null : max(0, $total - $base);
}

function qcd_widget()
{
    $rels = qcd_releases();
    if ($rels === null) {
        echo '<p>GitHub didn\'t answer just now. Try again in a minute.</p>';
        return;
    }
    qcd_snapshot();
    $days = get_option(QCD_OPTION, array());
    $total = qcd_total($rels);
    $by = array();
    foreach ($rels as $rel) foreach ($rel['files'] as $f) {
        $by[$f['platform']] = (isset($by[$f['platform']]) ? $by[$f['platform']] : 0) + $f['count'];
    }
    arsort($by);
    $w7 = qcd_since($days, $total, 7);
    $w30 = qcd_since($days, $total, 30);
    $first = $days ? array_key_first($days) : wp_date('Y-m-d');

    echo '<p style="font-size:15px;margin:0 0 .6em"><strong style="font-size:22px">' . number_format_i18n($total) . '</strong> downloads in all';
    echo ' &nbsp;·&nbsp; last 7 days: <strong>' . ($w7 === null ? '–' : number_format_i18n($w7)) . '</strong>';
    echo ' &nbsp;·&nbsp; last 30 days: <strong>' . ($w30 === null ? '–' : number_format_i18n($w30)) . '</strong></p>';
    if ($w7 === null || $w30 === null) {
        echo '<p style="color:#646970;margin:0 0 .8em">The 7- and 30-day counts start from the first daily snapshot (' . esc_html($first) . ').</p>';
    }
    echo '<p style="margin:0 0 .8em">';
    $bits = array();
    foreach ($by as $p => $c) $bits[] = esc_html($p) . ' <strong>' . number_format_i18n($c) . '</strong>';
    echo implode(' &nbsp;·&nbsp; ', $bits) . '</p>';

    echo '<table class="widefat striped" style="margin-bottom:.6em"><thead><tr><th>Release</th><th>Out</th><th style="text-align:right">Downloads</th></tr></thead><tbody>';
    foreach (array_slice($rels, 0, 10) as $rel) {
        $c = 0;
        foreach ($rel['files'] as $f) $c += $f['count'];
        $url = 'https://github.com/' . QCD_REPO . '/releases/tag/' . rawurlencode($rel['tag']);
        echo '<tr><td><a href="' . esc_url($url) . '">' . esc_html($rel['tag']) . '</a>' . ($rel['pre'] ? ' <em>beta</em>' : '') . '</td>'
            . '<td>' . esc_html($rel['date']) . '</td><td style="text-align:right">' . number_format_i18n($c) . '</td></tr>';
    }
    echo '</tbody></table>';
    echo '<p style="color:#646970;margin:0">From GitHub release files (not SHA256SUMS), checked at most hourly. Each release\'s own check after publishing downloads its DMG once. Page visits are in <a href="' . esc_url(admin_url('index.php?page=koko-analytics')) . '">Analytics</a>.</p>';
}

add_action('wp_dashboard_setup', function () {
    if (current_user_can('manage_options')) {
        wp_add_dashboard_widget('qcd_downloads', 'qlcconsole downloads', 'qcd_widget');
    }
});
