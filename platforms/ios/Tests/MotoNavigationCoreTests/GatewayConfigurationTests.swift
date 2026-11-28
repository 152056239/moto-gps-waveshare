import Foundation
import XCTest
@testable import MotoNavigationCore

final class GatewayConfigurationTests: XCTestCase {
    func testNASPublicHTTPGatewayAndRequestEndpoints() throws {
        let host = GatewayConfiguration.httpGatewayHost
        let port = GatewayConfiguration.httpGatewayPort
        let base = "http://\(host):\(port)"
        let otherPort = port == 9592 ? 9593 : 9592
        XCTAssertEqual(try GatewayConfiguration.normalizedURL(base).absoluteString, base + "/")
        for path in ["healthz", "v1/places", "v1/routes", "v1/route-options", "v1/map/tiles/15/1/2"] {
            XCTAssertTrue(GatewayConfiguration.allowsRequest(to: URL(string: "\(base)/\(path)")!))
        }
        for address in ["http://\(host)/", "http://\(host):\(otherPort)/",
                        "http://other.example.com:\(port)/", "http://\(host).example.com:\(port)/",
                        "ftp://\(host):\(port)/", "http://u:p@\(host):\(port)/"] {
            XCTAssertThrowsError(try GatewayConfiguration.normalizedURL(address), address)
            XCTAssertFalse(GatewayConfiguration.allowsRequest(to: URL(string: address)!), address)
        }
    }

    func testNormalizesHostAndTrailingSlashWithoutDroppingPrefix() throws {
        XCTAssertEqual(try GatewayConfiguration.normalizedURL("  https://NAV.example.com/moto-gps/api \n").absoluteString,
                       "https://nav.example.com/moto-gps/api/")
        XCTAssertEqual(try GatewayConfiguration.normalizedURL("https://gateway.example.com").absoluteString,
                       "https://gateway.example.com/")
        XCTAssertEqual(try GatewayConfiguration.normalizedURL("https://gateway.example.com:8443/custom/").absoluteString,
                       "https://gateway.example.com:8443/custom/")
    }

    func testRejectsUnsafeAmbiguousAndEndpointAddresses() {
        for address in ["", "http://nav.example.com", "nav.example.com", "https://", "https://example.invalid/",
                        "https://u:p@nav.example.com/", "https://nav.example.com/?key=secret", "https://nav.example.com/#x",
                        "https://nav.example.com/a b", "https://nav.example.com/../api", "https://nav.example.com/%2e%2e/api",
                        "https://nav.example.com:99999", "https://nav.example.com/healthz", "https://nav.example.com/v1/routes"] {
            XCTAssertThrowsError(try GatewayConfiguration.normalizedURL(address), address)
        }
    }

    func testSavedAddressSurvivesReloadAndInvalidSaveDoesNotReplaceIt() throws {
        let suite = "GatewayTests.\(UUID().uuidString)"
        let defaults = try XCTUnwrap(UserDefaults(suiteName: suite))
        defer { defaults.removePersistentDomain(forName: suite) }
        let saved = try GatewayConfiguration.save("https://own.example.com/api", defaults: defaults)
        let reloaded = try XCTUnwrap(UserDefaults(suiteName: suite))
        XCTAssertEqual(GatewayConfiguration.resolvedURL(defaults: reloaded, bundledAddress: "https://other.example.com"), saved)
        XCTAssertThrowsError(try GatewayConfiguration.save("http://bad.example.com", defaults: defaults))
        XCTAssertEqual(GatewayConfiguration.resolvedURL(defaults: defaults, bundledAddress: nil), saved)
    }

    func testCleanInstallUsesValidBuildDefaultButNeverPlaceholder() throws {
        let suite = "GatewayTests.\(UUID().uuidString)"
        let defaults = try XCTUnwrap(UserDefaults(suiteName: suite))
        defer { defaults.removePersistentDomain(forName: suite) }
        XCTAssertNil(GatewayConfiguration.resolvedURL(defaults: defaults, bundledAddress: "https://example.invalid/moto-gps/api/"))
        defaults.set("not a URL", forKey: GatewayConfiguration.defaultsKey)
        XCTAssertEqual(GatewayConfiguration.resolvedURL(defaults: defaults, bundledAddress: "https://nav.example.com/api")?.absoluteString,
                       "https://nav.example.com/api/")
    }
}
