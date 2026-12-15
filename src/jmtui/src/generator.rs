//! The siteswap generator in the Siteswap tab (the Mac's GeneratorSection, the web's GeneratorSection.tsx): its
//! choices kept in app.json under `jm_generator` in the web's JSON form, their defaults and ranges from the core
//! (`jm_generator_*`), and the patterns `jm_generate` lists for them.

use serde::Deserialize;
use serde_json::Value;

use crate::core;
use crate::engine::Engine;

/// A pattern the generator lists.
#[derive(Debug, Clone, PartialEq, Deserialize)]
pub struct Generated {
    pub site: String,
    /// Passes through the ground state.
    #[serde(deserialize_with = "flag")]
    pub ground: bool,
}

fn flag<'de, D: serde::Deserializer<'de>>(d: D) -> Result<bool, D::Error> {
    Ok(i64::deserialize(d)? == 1)
}

/// What the generator lists, shorter periods first and highest throws first.
#[derive(Debug, Clone, Default, PartialEq, Deserialize)]
pub struct GeneratorResult {
    pub patterns: Vec<Generated>,
    /// The list stops short: there are more.
    #[serde(deserialize_with = "flag")]
    pub more: bool,
}

impl GeneratorResult {
    pub fn parse(json: &str) -> Self {
        serde_json::from_str(json).unwrap_or_default()
    }
}

/// A whole-number choice's range.
#[derive(Debug, Clone, Copy, PartialEq, Eq)]
pub struct Range {
    pub min: i64,
    pub max: i64,
}

/// The range of `objects`, `period` or `maxThrow`.
pub fn range(key: &str) -> Range {
    let schema = core::generator_schema();
    let get = |end: &str| schema["ranges"][key][end].as_i64().unwrap_or(0);
    Range {
        min: get("min"),
        max: get("max"),
    }
}

/// The generator's choices and the patterns last listed for them.
pub struct Generator {
    /// `{"kind":"async","objects":3,...}`, always valid.
    pub options: Value,
    listed: Option<(Value, GeneratorResult)>,
}

impl Generator {
    /// The choices as stored (None or anything not valid takes the defaults).
    pub fn new(stored: Option<&Value>) -> Self {
        Self {
            options: core::generator_options(stored.unwrap_or(&Value::Null)),
            listed: None,
        }
    }

    pub fn text(&self, key: &str) -> &str {
        self.options[key].as_str().unwrap_or("")
    }

    pub fn number(&self, key: &str) -> i64 {
        self.options[key].as_i64().unwrap_or(0)
    }

    pub fn flag(&self, key: &str) -> bool {
        self.options[key].as_bool() == Some(true)
    }

    /// Bounce is not offered with multiplex: the engine bounces no multiplex.
    pub fn bounce(&self) -> &str {
        if self.flag("multiplex") {
            "off"
        } else {
            self.text("bounce")
        }
    }

    /// Sets a choice, kept valid; true when it changed.
    pub fn set(&mut self, key: &str, value: Value) -> bool {
        let mut options = self.options.clone();
        options[key] = value;
        let options = core::generator_options(&options);
        let changed = options != self.options;
        self.options = options;
        changed
    }

    /// The patterns listed for the choices as they are, if they were listed.
    pub fn listed(&self) -> Option<&GeneratorResult> {
        self.listed.as_ref().filter(|(o, _)| *o == self.options).map(|(_, r)| r)
    }

    /// The patterns for the choices, listed again when they changed.
    pub fn result(&mut self, engine: &Engine) -> &GeneratorResult {
        if self.listed.as_ref().is_none_or(|(o, _)| *o != self.options) {
            let args = core::generator_args(&self.options);
            let result = GeneratorResult::parse(&engine.generate(&args));
            self.listed = Some((self.options.clone(), result));
        }
        &self.listed.as_ref().expect("listed").1
    }
}

#[cfg(test)]
mod tests {
    use super::*;

    #[test]
    fn the_result_reads_from_the_engines_json() {
        let result =
            GeneratorResult::parse(r#"{"patterns":[{"site":"744","ground":0},{"site":"3","ground":1}],"more":1}"#);
        assert_eq!(result.patterns.len(), 2);
        assert!(!result.patterns[0].ground && result.patterns[1].ground && result.more);
        assert_eq!(GeneratorResult::parse("nonsense"), GeneratorResult::default());
    }

    #[test]
    fn choices_stay_valid() {
        let mut generator = Generator::new(None);
        assert_eq!(generator.text("kind"), "async");
        let objects = range("objects");
        assert!(objects.min >= 1 && objects.max > objects.min);
        assert!(generator.set("objects", (objects.max + 5).into()));
        assert_eq!(generator.number("objects"), objects.max, "clamped");
        assert!(!generator.set("objects", (objects.max + 1).into()));
        generator.set("bounce", "lift".into());
        generator.set("multiplex", true.into());
        assert_eq!(generator.bounce(), "off");
    }
}
