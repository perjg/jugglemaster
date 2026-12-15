//! The man page lists the keys of `keys::listed`, in its order and with its English text, and names
//! the crate's version.

use jmtui::keys;
use jmtui::strings::EN;

fn expected() -> Vec<(String, String)> {
    keys::listed(&EN)
}

#[test]
fn man_page_lists_the_keys() {
    let man = include_str!("../jmtui.1");
    let section = man
        .split("\n.SH KEYS\n")
        .nth(1)
        .and_then(|rest| rest.split("\n.PP\n").next())
        .expect("a KEYS section ending in .PP");
    let mut listed = Vec::new();
    let mut lines = section.lines();
    while let Some(line) = lines.next() {
        if line == ".TP" {
            let keys = lines.next().and_then(|l| l.strip_prefix(".B ")).expect(".B key");
            let what = lines.next().expect("what the key does");
            listed.push((keys.replace("\\-", "-"), what.to_owned()));
        }
    }
    assert_eq!(listed, expected());
}

#[test]
fn man_page_names_the_version() {
    let man = include_str!("../jmtui.1");
    let title = man.lines().next().unwrap_or("");
    assert!(
        title.contains(&format!("\"jmtui {}\"", env!("CARGO_PKG_VERSION"))),
        "{title}"
    );
}
