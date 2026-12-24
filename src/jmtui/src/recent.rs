//! The recent siteswaps and library patterns, with favourites (the web's useRecentItems, the Mac's RecentStore):
//! all favourites followed by the ten most recent unstarred items. Kept in app.json under the web's and the Mac's
//! names and in their JSON form.

use serde::{Deserialize, Serialize};

use crate::library::{Category, Pattern, Play};
use crate::player::JUGGLESAVER_STYLE;

/// An entry of a recent list; `same_entry` decides which entries replace each other.
pub trait RecentItem: Clone {
    fn favorite(&self) -> bool;
    fn set_favorite(&mut self, on: bool);
    fn same_entry(&self, other: &Self) -> bool;
}

#[derive(Debug, Clone, PartialEq, Serialize, Deserialize)]
pub struct RecentSiteswap {
    pub site: String,
    pub style: String,
    #[serde(default, deserialize_with = "null_false")]
    pub favorite: bool,
}

/// A missing or null flag reads as false, as the Mac's decoder takes it.
fn null_false<'de, D: serde::Deserializer<'de>>(d: D) -> Result<bool, D::Error> {
    Ok(Option::<bool>::deserialize(d)?.unwrap_or(false))
}

impl RecentItem for RecentSiteswap {
    fn favorite(&self) -> bool {
        self.favorite
    }

    fn set_favorite(&mut self, on: bool) {
        self.favorite = on;
    }

    fn same_entry(&self, other: &Self) -> bool {
        self.site == other.site
    }
}

#[derive(Debug, Clone, PartialEq, Serialize, Deserialize)]
#[serde(rename_all = "camelCase")]
pub struct RecentPattern {
    pub name: String,
    pub data: String,
    pub style: String,
    pub category_id: String,
    pub category_name: String,
    /// "js" for a JuggleSaver library pattern; older entries say so with style "JuggleSaver".
    #[serde(default, skip_serializing_if = "Option::is_none")]
    pub engine: Option<String>,
    /// The library pattern's height and dwell ratios.
    #[serde(default, skip_serializing_if = "Option::is_none")]
    pub hr: Option<f64>,
    #[serde(default, skip_serializing_if = "Option::is_none")]
    pub dr: Option<f64>,
    #[serde(default, deserialize_with = "null_false")]
    pub favorite: bool,
    /// The objects a favourite was saved with ("" for the pattern's own), as a link names them.
    #[serde(default, skip_serializing_if = "Option::is_none")]
    pub object: Option<String>,
}

impl RecentPattern {
    /// A library pattern as `version` plays it, browsed in `category`.
    pub fn new(pattern: &Pattern, play: &Play, version: &str, category: Option<&Category>) -> Self {
        Self {
            name: pattern.name.clone(),
            data: play.site.clone(),
            style: play.style.clone(),
            category_id: category.map_or_else(String::new, |c| c.id.clone()),
            category_name: category.map_or_else(String::new, |c| c.label.clone()),
            engine: (version == "js").then(|| "js".to_owned()),
            hr: Some(play.hr),
            dr: Some(play.dr),
            favorite: false,
            object: None,
        }
    }

    /// Whether this is a JuggleSaver library pattern.
    pub fn is_juggle_saver(&self) -> bool {
        self.engine.as_deref() == Some("js") || self.style == JUGGLESAVER_STYLE
    }

    /// The site shown after the name: none when it is long, places its throws or is the name.
    pub fn shown_site(&self) -> Option<&str> {
        let placed = self.data.contains("@(") || self.data.contains(">(");
        (self.name != self.data && self.data.chars().count() <= 24 && !placed).then_some(self.data.as_str())
    }

    /// "Name (site)", or the name alone.
    pub fn title(&self) -> String {
        match self.shown_site() {
            Some(site) => format!("{} ({site})", self.name),
            None => self.name.clone(),
        }
    }
}

impl RecentItem for RecentPattern {
    fn favorite(&self) -> bool {
        self.favorite
    }

    fn set_favorite(&mut self, on: bool) {
        self.favorite = on;
    }

    fn same_entry(&self, other: &Self) -> bool {
        self.data == other.data && self.style == other.style
    }
}

/// How many unstarred entries a list keeps.
pub const MAX_ITEMS: usize = 10;

/// Favourites first, each group in its order.
fn favorites_first<T: RecentItem>(items: Vec<T>) -> Vec<T> {
    let (mut favorites, rest): (Vec<T>, Vec<T>) = items.into_iter().partition(RecentItem::favorite);
    favorites.extend(rest.into_iter().take(MAX_ITEMS));
    favorites
}

/// Moves `item` to the front; re-adding a favourite keeps it a favourite.
pub fn push<T: RecentItem>(items: &mut Vec<T>, mut item: T) {
    if items.iter().any(|e| e.same_entry(&item) && e.favorite()) {
        item.set_favorite(true);
    }
    items.retain(|e| !e.same_entry(&item));
    items.insert(0, item);
    *items = favorites_first(std::mem::take(items));
}

pub fn remove<T: RecentItem>(items: &mut Vec<T>, item: &T) {
    items.retain(|e| !e.same_entry(item));
}

/// Stars or unstars `item`; `change` adjusts the entry as it becomes a favourite (true) or stops being one.
pub fn toggle_favorite<T: RecentItem>(items: &mut Vec<T>, item: &T, change: impl Fn(&mut T, bool)) {
    let toggled = items
        .drain(..)
        .map(|mut e| {
            if e.same_entry(item) {
                let on = !e.favorite();
                e.set_favorite(on);
                change(&mut e, on);
            }
            e
        })
        .collect();
    *items = favorites_first(toggled);
}

#[cfg(test)]
mod tests {
    use super::*;

    fn site(site: &str) -> RecentSiteswap {
        RecentSiteswap {
            site: site.into(),
            style: "Normal".into(),
            favorite: false,
        }
    }

    #[test]
    fn recent_items_keep_favourites_and_ten_other_entries() {
        let mut items = Vec::new();
        for s in ["3", "441", "531"] {
            push(&mut items, site(s));
        }
        assert_eq!(items[0].site, "531");
        toggle_favorite(&mut items, &site("3"), |_, _| {});
        assert_eq!(items[0].site, "3");
        assert!(items[0].favorite);
        push(&mut items, site("3"));
        assert!(items[0].favorite, "re-adding keeps the star");
        push(&mut items, site("97531"));
        assert_eq!(
            items.iter().map(|i| i.site.as_str()).collect::<Vec<_>>(),
            ["3", "97531", "531", "441"]
        );
        for n in 0..20 {
            push(&mut items, site(&format!("{}", n + 10)));
        }
        assert_eq!(items.len(), MAX_ITEMS + 1);
        assert!(items[0].favorite);
        remove(&mut items, &site("3"));
        assert!(items.iter().all(|i| i.site != "3"));
    }

    #[test]
    fn they_read_as_the_web_writes_them() {
        let json = r#"[{"name":"Mills Mess","data":"3","style":"Mills Mess","categoryId":"tricks-3",
            "categoryName":"Tricks › 3 balls","favorite":true}]"#;
        let items: Vec<RecentPattern> = serde_json::from_str(json).unwrap();
        assert!(items[0].favorite && !items[0].is_juggle_saver());
        assert_eq!(items[0].title(), "Mills Mess (3)");
        let siteswaps: Vec<RecentSiteswap> =
            serde_json::from_str(r#"[{"site":"531","style":"Normal"},{"site":"3","style":"Normal","favorite":null}]"#)
                .unwrap();
        assert!(!siteswaps[0].favorite && !siteswaps[1].favorite);
    }
}
