<?php
/*
 * Plugin Name: qlcconsole guide search
 * Description: The user guide's search box (/guide/) searches the guide only: a search with qlc_guide=1 returns pages under /guide/, nothing else. The site's own search stays site-wide.
 * Version: 1.0
 *
 * Source: tools/site/wp/qlc-guide-search.php in the qlcconsole repo; deployed as a must-use plugin
 * (wp-content/mu-plugins/), as qlc-course-feedback.php is. Without it the guide's box still works,
 * as a site-wide search.
 */

if (!defined('ABSPATH'))
    exit;

add_filter('query_vars', function ($vars) {
    $vars[] = 'qlc_guide';
    return $vars;
});

add_action('pre_get_posts', function ($q) {
    if (is_admin() || !$q->is_main_query() || !$q->is_search() || $q->get('qlc_guide') !== '1')
        return;
    $guide = get_page_by_path('guide');
    if (!$guide)
        return;
    $ids = get_pages(['child_of' => $guide->ID, 'fields' => 'ids', 'post_status' => 'publish']);
    $ids = array_map(function ($p) { return is_object($p) ? $p->ID : (int) $p; }, $ids);
    $ids[] = $guide->ID;
    $q->set('post_type', 'page');
    $q->set('post__in', $ids);
    $q->set('posts_per_page', 30);
});
