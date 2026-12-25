<?php
/*
 * Plugin Name: qlcconsole search
 * Description: Each page's search title, description and link preview (from tools/site/search.txt), and the redirects from old copies of Getting started. Installed by tools/site/load.py; edit it in the repo, not here.
 *
 * load.py writes the option qlcconsole_search on every publish:
 *   { "<page ID>": { "title": ..., "description": ..., "image": url }, ... }
 */

if (!defined('ABSPATH')) {
    exit;
}

/* What the page being shown has, or null (an archive, a 404, a search). */
function qcs_entry()
{
    if (!is_singular() && !is_front_page() && !is_home()) {
        return null;
    }
    $all = get_option('qlcconsole_search');
    $id = get_queried_object_id();
    return is_array($all) && isset($all[$id]) ? $all[$id] : null;
}

add_filter('pre_get_document_title', function ($title) {
    $e = qcs_entry();
    return $e && !is_paged() ? esc_html($e['title']) : $title;
}, 20);

add_action('wp_head', function () {
    $e = qcs_entry();
    if (!$e || is_paged()) {
        return;
    }
    $url = is_front_page() ? home_url('/') : get_permalink(get_queried_object_id());
    $tag = function ($attr, $name, $value) {
        printf("<meta %s=\"%s\" content=\"%s\">\n", $attr, $name, esc_attr($value));
    };
    $tag('name', 'description', $e['description']);
    $tag('property', 'og:site_name', 'qlcconsole');
    $tag('property', 'og:type', is_single() ? 'article' : 'website');
    $tag('property', 'og:title', $e['title']);
    $tag('property', 'og:description', $e['description']);
    $tag('property', 'og:url', $url);
    $tag('property', 'og:image', $e['image']);
    $tag('name', 'twitter:card', 'summary_large_image');
    if (is_front_page()) {
        // The name Google shows above a result.
        echo '<script type="application/ld+json">'
            . wp_json_encode(['@context' => 'https://schema.org', '@type' => 'WebSite',
                              'name' => 'qlcconsole', 'url' => home_url('/')], JSON_UNESCAPED_SLASHES | JSON_HEX_TAG)
            . "</script>\n";
    }
}, 5);

/* Publishes before 2026-12-20 each left a copy of the guide's Getting
   started at the top level (/getting-started-2/ and up, with its pages).
   load.py puts the copies in the trash; their addresses go to the real ones. */
add_action('template_redirect', function () {
    $path = (string) parse_url($_SERVER['REQUEST_URI'] ?? '', PHP_URL_PATH);
    if (preg_match('#^/getting-started-\d+(/(?:[a-z0-9-]+/?)?)?$#', $path, $m)) {
        wp_safe_redirect(home_url('/guide/getting-started' . trailingslashit($m[1] ?? '')), 301);
        exit;
    }
}, 0);
