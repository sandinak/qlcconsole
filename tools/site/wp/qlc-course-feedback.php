<?php
/*
 * Plugin Name: qlcconsole course feedback
 * Description: End-of-section feedback for the qlcconsole course: 0-5 stars and an optional comment, with the lesson filled in from the course page's link. Stores no IP address, browser or name. Shortcode: [qlc_course_feedback]. Entries: Course feedback in the admin menu (CSV export there).
 * Version: 1.1
 *
 * Source: tools/site/wp/qlc-course-feedback.php in the qlcconsole repo; deployed as a must-use plugin.
 * The course's student pages link here as <page>?lesson=<id>&stars=<0-5>.
 */

if (!defined('ABSPATH'))
    exit;

const QLC_FB_TYPE = 'qlc_feedback';
const QLC_FB_MAX_COMMENT = 1000;
const QLC_FB_MAX_PER_HOUR = 200;     // the whole site, a flood guard (no per-person data is kept)
const QLC_FB_MIN_SECONDS = 3;        // a person takes longer than this to fill it in

function qlc_fb_lesson($raw)
{
    $raw = is_string($raw) ? trim(wp_unslash($raw)) : '';
    return preg_match('/^[A-Za-z0-9.\-]{1,12}$/', $raw) ? $raw : '';
}

function qlc_fb_stars($raw)
{
    if (!is_string($raw) || !preg_match('/^[0-5]$/', $raw))
        return -1;
    return (int) $raw;
}

function qlc_fb_stamp_sig($t)
{
    return hash_hmac('sha256', 'qlc_fb|' . $t, wp_salt('nonce'));
}

add_action('init', function () {
    register_post_type(QLC_FB_TYPE, [
        'labels' => [
            'name' => 'Course feedback',
            'singular_name' => 'Course feedback',
            'menu_name' => 'Course feedback',
            'all_items' => 'All feedback',
        ],
        'public' => false,
        'show_ui' => true,
        'show_in_menu' => true,
        'show_in_rest' => false,
        'exclude_from_search' => true,
        'menu_icon' => 'dashicons-star-filled',
        'supports' => ['title', 'editor'],
        'capability_type' => 'post',
        'capabilities' => ['create_posts' => 'do_not_allow'],
        'map_meta_cap' => true,
    ]);
});

// Only admins see the entries.
add_filter('map_meta_cap', function ($caps, $cap, $user_id, $args) {
    if (in_array($cap, ['edit_post', 'read_post', 'delete_post'], true) && !empty($args[0])
        && get_post_type($args[0]) === QLC_FB_TYPE)
        return ['manage_options'];
    return $caps;
}, 10, 4);

add_shortcode('qlc_course_feedback', function () {
    if (isset($_GET['thanks']))
        return '<p class="qlc-fb-thanks"><strong>Thanks: your feedback was sent.</strong> You can close this page.</p>';

    $lesson = qlc_fb_lesson($_GET['lesson'] ?? '');
    $stars = qlc_fb_stars($_GET['stars'] ?? '');
    $t = (string) time();
    $action = esc_url(admin_url('admin-post.php'));
    ob_start();
    if (isset($_GET['sent']) && $_GET['sent'] === '0')
        echo '<p class="qlc-fb-error"><strong>That didn\'t send.</strong> Pick a lesson and a number of stars, wait a few seconds, then try again.</p>';
    ?>
<form class="qlc-fb" method="post" action="<?php echo $action; ?>">
  <input type="hidden" name="action" value="qlc_course_feedback">
  <input type="hidden" name="t" value="<?php echo esc_attr($t); ?>">
  <input type="hidden" name="ts" value="<?php echo esc_attr(qlc_fb_stamp_sig($t)); ?>">
  <?php wp_nonce_field('qlc_course_feedback', 'qlc_fb_nonce'); ?>
  <?php if ($lesson !== ''):
      // Came from a course page's link: the lesson is fixed, shown as words, sent hidden.
      if (preg_match('/^level-(\d+)$/i', $lesson, $m))
          $shown = 'Level ' . $m[1];
      elseif (preg_match('/^(\d+)-(\d+)$/', $lesson, $m))
          $shown = 'Lesson ' . $m[1] . '.' . $m[2];
      else
          $shown = 'Lesson ' . $lesson; ?>
  <p class="qlc-fb-lesson"><strong><?php echo esc_html($shown); ?></strong></p>
  <input type="hidden" name="lesson" value="<?php echo esc_attr($lesson); ?>">
  <?php else: ?>
  <p>
    <label for="qlc-fb-lesson">Lesson</label><br>
    <input id="qlc-fb-lesson" name="lesson" type="text" maxlength="12" pattern="[A-Za-z0-9.\-]{1,12}" required
           value="" placeholder="for example 1-1">
  </p>
  <?php endif; ?>
  <fieldset>
    <legend>How was this section? (0 = not useful, 5 = very useful)</legend>
    <?php for ($i = 5; $i >= 0; --$i): ?>
      <label style="display:block;white-space:nowrap;margin:.25em 0;cursor:pointer">
        <input type="radio" name="stars" value="<?php echo $i; ?>" required<?php checked($stars, $i); ?>>
        <span style="display:inline-block;min-width:1.2em;text-align:right"><?php echo $i; ?></span>
        <span aria-hidden="true" style="letter-spacing:.1em"><?php echo str_repeat('★', $i) . str_repeat('☆', 5 - $i); ?></span>
      </label>
    <?php endfor; ?>
  </fieldset>
  <p>
    <label for="qlc-fb-comment">Comments (optional: what helped, what was confusing)</label><br>
    <textarea id="qlc-fb-comment" name="comment" rows="5" cols="60" maxlength="<?php echo QLC_FB_MAX_COMMENT; ?>"></textarea>
  </p>
  <p style="position:absolute;left:-9999px" aria-hidden="true">
    <label for="qlc-fb-website">Leave this empty</label>
    <input id="qlc-fb-website" name="website" type="text" tabindex="-1" autocomplete="off">
  </p>
  <p><small>Please don't write your name or anything that identifies you. We don't store your name, email or IP address.</small></p>
  <p><button type="submit">Send feedback</button></p>
</form>
<?php
    return ob_get_clean();
});

function qlc_fb_receive()
{
    $back = wp_get_referer() ?: home_url('/course-feedback/');
    $fail = function () use ($back) {
        wp_safe_redirect(add_query_arg('sent', '0', remove_query_arg('thanks', $back)));
        exit;
    };

    if (!isset($_POST['qlc_fb_nonce']) || !wp_verify_nonce($_POST['qlc_fb_nonce'], 'qlc_course_feedback'))
        $fail();
    if (!empty($_POST['website']))                       // the trap field
        $fail();
    $t = isset($_POST['t']) ? (string) $_POST['t'] : '';
    $ts = isset($_POST['ts']) ? (string) $_POST['ts'] : '';
    if (!ctype_digit($t) || !hash_equals(qlc_fb_stamp_sig($t), $ts))
        $fail();
    $age = time() - (int) $t;
    if ($age < QLC_FB_MIN_SECONDS || $age > DAY_IN_SECONDS)
        $fail();

    $lesson = qlc_fb_lesson($_POST['lesson'] ?? '');
    $stars = qlc_fb_stars($_POST['stars'] ?? '');
    if ($lesson === '' || $stars < 0)
        $fail();
    $comment = sanitize_textarea_field(wp_unslash($_POST['comment'] ?? ''));
    $comment = mb_substr($comment, 0, QLC_FB_MAX_COMMENT);

    $count = (int) get_transient('qlc_fb_hour');
    if ($count >= QLC_FB_MAX_PER_HOUR)
        $fail();
    set_transient('qlc_fb_hour', $count + 1, HOUR_IN_SECONDS);

    $id = wp_insert_post([
        'post_type' => QLC_FB_TYPE,
        'post_status' => 'private',
        'post_title' => sprintf('%s · %d★', $lesson, $stars),
        'post_content' => $comment,
        'post_author' => 0,
    ], true);
    if (is_wp_error($id))
        $fail();
    update_post_meta($id, 'lesson', $lesson);
    update_post_meta($id, 'stars', $stars);

    wp_safe_redirect(add_query_arg('thanks', '1', remove_query_arg(['lesson', 'stars', 'sent'], $back)));
    exit;
}
add_action('admin_post_nopriv_qlc_course_feedback', 'qlc_fb_receive');
add_action('admin_post_qlc_course_feedback', 'qlc_fb_receive');

// Keep the form page out of the site's page lists (the top bar is a page-list block): it is
// reached only from the course's star links. The admin still lists it.
add_filter('get_pages', function ($pages) {
    if (is_admin() || !is_array($pages))
        return $pages;
    return array_values(array_filter($pages, function ($p) {
        return !(is_object($p) && has_shortcode((string) $p->post_content, 'qlc_course_feedback'));
    }));
});

// Keep the form page out of search engines.
add_filter('wp_robots', function ($robots) {
    if (is_singular() && has_shortcode((string) get_post_field('post_content', get_queried_object_id()), 'qlc_course_feedback'))
        $robots['noindex'] = true;
    return $robots;
});

// And off the sitemap: a page listed there and marked noindex is an error in
// Google's Search Console.
add_filter('wp_sitemaps_posts_query_args', function ($args, $post_type) {
    if ($post_type !== 'page')
        return $args;
    $forms = get_posts(['post_type' => 'page', 'post_status' => 'publish', 's' => '[qlc_course_feedback',
                        'numberposts' => -1, 'fields' => 'ids']);
    $args['post__not_in'] = array_merge($args['post__not_in'] ?? [], $forms);
    return $args;
}, 10, 2);

// Admin list: lesson and stars columns, filter by lesson, CSV export.
add_filter('manage_' . QLC_FB_TYPE . '_posts_columns', function ($cols) {
    return ['cb' => $cols['cb'] ?? '', 'title' => 'Entry', 'lesson' => 'Lesson', 'stars' => 'Stars',
            'comment' => 'Comment', 'date' => 'Date'];
});
add_action('manage_' . QLC_FB_TYPE . '_posts_custom_column', function ($col, $id) {
    if ($col === 'lesson')
        echo esc_html(get_post_meta($id, 'lesson', true));
    elseif ($col === 'stars')
        echo esc_html(get_post_meta($id, 'stars', true));
    elseif ($col === 'comment')
        echo esc_html(wp_trim_words(get_post_field('post_content', $id), 30));
}, 10, 2);
add_action('admin_notices', function () {
    $screen = get_current_screen();
    if (!$screen || $screen->id !== 'edit-' . QLC_FB_TYPE || !current_user_can('manage_options'))
        return;
    $url = wp_nonce_url(admin_url('admin-post.php?action=qlc_feedback_csv'), 'qlc_feedback_csv');
    echo '<div class="notice notice-info"><p><a class="button" href="' . esc_url($url) . '">Download all as CSV</a></p></div>';
});
add_action('admin_post_qlc_feedback_csv', function () {
    if (!current_user_can('manage_options') || !check_admin_referer('qlc_feedback_csv'))
        wp_die('Not allowed.');
    nocache_headers();
    header('Content-Type: text/csv; charset=utf-8');
    header('Content-Disposition: attachment; filename="course-feedback-' . gmdate('Y-m-d') . '.csv"');
    $out = fopen('php://output', 'w');
    fputcsv($out, ['date', 'lesson', 'stars', 'comment']);
    $q = new WP_Query(['post_type' => QLC_FB_TYPE, 'post_status' => 'private', 'posts_per_page' => -1,
                       'orderby' => 'date', 'order' => 'ASC', 'no_found_rows' => true]);
    foreach ($q->posts as $p) {
        $comment = $p->post_content;
        if ($comment !== '' && strpbrk($comment[0], '=+-@') !== false)   // never a spreadsheet formula
            $comment = "'" . $comment;
        fputcsv($out, [get_the_date('Y-m-d H:i', $p), get_post_meta($p->ID, 'lesson', true),
                       get_post_meta($p->ID, 'stars', true), $comment]);
    }
    fclose($out);
    exit;
});
