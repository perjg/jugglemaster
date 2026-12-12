import Foundation
import JMCore

/// Calls into the apps' shared logic (src/jmlib/core, jm_core.h). Values cross as JSON text; a string the core
/// returns is only kept until its next call on the same thread, so it is copied at once.
enum Core {
    static func string(_ result: UnsafePointer<CChar>?) -> String {
        result.map { String(cString: $0) } ?? ""
    }

    /// The core's JSON as `type`; nil, and a failed assertion in debug builds, when it is not one. A JSON null the
    /// core may return decodes as an optional `type`.
    static func decode<T: Decodable>(_ type: T.Type, _ result: UnsafePointer<CChar>?) -> T? {
        let text = string(result)
        do {
            return try JSONDecoder().decode(type, from: Data(text.utf8))
        } catch {
            assertionFailure("jmcore returned \(text), not a \(T.self): \(error)")
            return nil
        }
    }

    /// A value as JSON for the core; a number JSON has none for (NaN, infinity) goes as a string, which the core
    /// reads as not given.
    static func encode<T: Encodable>(_ value: T) -> String {
        let encoder = JSONEncoder()
        encoder.outputFormatting = .sortedKeys
        encoder.nonConformingFloatEncodingStrategy = .convertToString(
            positiveInfinity: "Infinity", negativeInfinity: "-Infinity", nan: "NaN")
        return (try? encoder.encode(value)).map { String(decoding: $0, as: UTF8.self) } ?? "null"
    }

    /// The core's version: the JSON it reads and writes changes only with it.
    static var version: Int { Int(jm_core_version()) }
}
