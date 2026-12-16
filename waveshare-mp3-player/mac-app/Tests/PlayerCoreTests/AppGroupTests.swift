import PlayerCore
import XCTest

final class AppGroupTests: XCTestCase {
    func testSkipsBrokenAndDuplicateAppEntries() {
        let info = PlayerInfo("apps=:,:missingID,missingName:,cards:Flashcards,cards:Duplicate,merge:2048")
        XCTAssertEqual(info.apps.map(\.name), ["Flashcards", "2048"])
    }

    func testSchoolListOverridesFallbackAndNeverInventsApps() {
        let explicit = PlayerInfo("""
            version=1.0.0
            apps=chess:Chess,cards:Flashcards,lab:Chem Lab,dots:Dots & Boxes
            school=cards,lab
            """)
        XCTAssertEqual(explicit.games.map(\.id), ["chess", "dots"])
        XCTAssertEqual(explicit.school.map(\.id), ["cards", "lab"])
        XCTAssertEqual(explicit.apps.map(\.school), [false, true, true, false])

        let emptySchool = PlayerInfo("version=1.0.0\napps=chess:Chess,cards:Flashcards\nschool=\n")
        XCTAssertEqual(emptySchool.games.map(\.id), ["chess", "cards"])
        XCTAssertTrue(emptySchool.school.isEmpty)

        let legacyGamesOnly = PlayerInfo("version=1.0.0\napps=chess:Chess,dots:Dots & Boxes\n")
        XCTAssertEqual(legacyGamesOnly.games.map(\.id), ["chess", "dots"])
        XCTAssertTrue(legacyGamesOnly.school.isEmpty)

        let legacyMixed = PlayerInfo("""
            version=1.0.0
            apps=chess:Chess,cards:Flashcards,geometry:Geometry,units:Units,moles:Moles,atoms:Atoms,pong:Ping Pong,extra:Extra
            """)
        XCTAssertEqual(legacyMixed.games.map(\.id), ["chess", "pong", "extra"])
        XCTAssertEqual(legacyMixed.school.map(\.id), ["cards", "geometry", "units", "moles", "atoms"])

        let missing = PlayerInfo()
        XCTAssertTrue(missing.apps.isEmpty)
        XCTAssertTrue(missing.games.isEmpty)
        XCTAssertTrue(missing.school.isEmpty)
    }

    func testGroupVisibilityTogglesMovesAndDragReorder() {
        let info = PlayerInfo("""
            version=1.0.0
            apps=chess:Chess,dots:Dots & Boxes,four:Four in a Row,cards:Flashcards,geometry:Geometry,atoms:Atoms
            school=cards,geometry,atoms
            """)
        var settings = Settings("queue=1\ndelete=0\napps=atoms,dots,cards,chess\n")
        XCTAssertEqual(settings.visibleApps(in: info, school: false).map(\.id), ["dots", "chess"])
        XCTAssertEqual(settings.hiddenApps(in: info, school: false).map(\.id), ["four"])
        XCTAssertEqual(settings.visibleApps(in: info, school: true).map(\.id), ["atoms", "cards"])
        XCTAssertEqual(settings.hiddenApps(in: info, school: true).map(\.id), ["geometry"])

        settings.moveApp("dots", by: -1, in: info)
        settings.moveApp("chess", by: 1, in: info)
        settings.moveApp("atoms", by: -1, in: info)
        settings.moveApp("cards", by: 1, in: info)
        XCTAssertEqual(settings.visibleApps(in: info, school: false).map(\.id), ["dots", "chess"])
        XCTAssertEqual(settings.visibleApps(in: info, school: true).map(\.id), ["atoms", "cards"])

        settings.moveApp("chess", by: -1, in: info)
        XCTAssertEqual(settings.visibleApps(in: info, school: false).map(\.id), ["chess", "dots"])
        XCTAssertEqual(settings.visibleApps(in: info, school: true).map(\.id), ["atoms", "cards"])

        settings.setApp("four", visible: true, in: info)
        XCTAssertEqual(settings.visibleApps(in: info, school: false).map(\.id), ["chess", "dots", "four"])
        XCTAssertTrue(settings.hiddenApps(in: info, school: false).isEmpty)
        XCTAssertEqual(settings.visibleApps(in: info, school: true).map(\.id), ["atoms", "cards"])

        XCTAssertFalse(settings.reorderApp("four", onto: "atoms", in: info))
        XCTAssertFalse(settings.reorderApp("atoms", onto: "chess", in: info))
        XCTAssertFalse(settings.reorderApp("geometry", onto: "atoms", in: info))
        XCTAssertTrue(settings.reorderApp("four", onto: "chess", in: info))
        XCTAssertEqual(settings.visibleApps(in: info, school: false).map(\.id), ["four", "chess", "dots"])
        XCTAssertEqual(settings.visibleApps(in: info, school: true).map(\.id), ["atoms", "cards"])

        settings.setApp("geometry", visible: true, in: info)
        XCTAssertTrue(settings.reorderApp("atoms", onto: "geometry", in: info))
        XCTAssertEqual(settings.visibleApps(in: info, school: true).map(\.id), ["cards", "geometry", "atoms"])
        XCTAssertEqual(settings.visibleApps(in: info, school: false).map(\.id), ["four", "chess", "dots"])

        for id in info.apps.map(\.id) {
            settings.setApp(id, visible: false, in: info)
        }
        XCTAssertEqual(settings.apps, [])
        XCTAssertTrue(settings.text().contains("apps=\n"))
    }
}
