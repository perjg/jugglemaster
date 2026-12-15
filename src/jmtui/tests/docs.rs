//! The README and the man page list the keys of `keys::listed`, in its order and with its English text, and the
//! man page names the crate's version.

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
fn readme_lists_the_keys() {
    let readme = include_str!("../README.md");
    let section = readme.split("\n## Keys\n").nth(1).expect("a Keys section");
    let listed: Vec<(String, String)> = section
        .lines()
        .skip_while(|l| !l.starts_with('|'))
        .take_while(|l| l.starts_with('|'))
        .skip(2)
        .map(|row| {
            let cells: Vec<&str> = row.trim_matches('|').split(" | ").map(str::trim).collect();
            (cells[0].trim_matches('`').to_owned(), cells[1].to_owned())
        })
        .collect();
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
