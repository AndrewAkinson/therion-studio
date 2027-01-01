#include "../../src/core/ProjectEquateLinkScanner.h"
#include "../../src/core/ProjectStructureIndex.h"

#include <QDir>
#include <QFile>
#include <QTemporaryDir>

#include <QtTest/QtTest>

using namespace TherionStudio;

namespace
{
bool writeTextFile(const QString &filePath, const QString &contents)
{
    QFile file(filePath);
    if (!file.open(QIODevice::WriteOnly | QIODevice::Truncate | QIODevice::Text)) {
        return false;
    }

    const QByteArray encodedContents = contents.toUtf8();
    return file.write(encodedContents) == encodedContents.size();
}
}

class ProjectStructureIndexQTest final : public QObject
{
    Q_OBJECT

private slots:
    void resolvesScrapStationNamePrefixAndSuffix()
    {
        QTemporaryDir tempDir;
        QVERIFY(tempDir.isValid());

        QDir projectDir(tempDir.path());
        QVERIFY(projectDir.mkpath(QStringLiteral("maps")));
        QVERIFY(writeTextFile(projectDir.filePath(QStringLiteral("root.th")),
                              QStringLiteral(
                                  "survey cave\n"
                                  "  input maps/map.th2\n"
                                  "  centerline\n"
                                  "    data normal from to length compass clino\n"
                                  "    pre1suf pre2suf 1 0 0\n"
                                  "    pre3 pre4 1 0 0\n"
                                  "    1 1 1 0 0\n"
                                  "  endcenterline\n"
                                  "endsurvey cave\n")));
        QVERIFY(writeTextFile(projectDir.filePath(QStringLiteral("maps/map.th2")),
                              QStringLiteral(
                                  "scrap s -station-names pre suf\n"
                                  "point 0 0 station -name 1\n"
                                  "point 1 1 station -name 2\n"
                                  "point 2 2 station -name missing\n"
                                  "endscrap\n"
                                  "scrap s2 -station-names pre []\n"
                                  "point 3 3 station -name 3\n"
                                  "endscrap\n"
                                  "scrap s3 -station-names \"\" @cave\n"
                                  "point 4 4 station -name 1@cave\n"
                                  "endscrap\n")));

        QString errorMessage;
        const ProjectIndexSnapshot snapshot =
            ProjectStructureIndex::scanProjectIndex(projectDir.path(), &errorMessage);
        QVERIFY2(errorMessage.isEmpty(), qPrintable(errorMessage));

        QStringList unknownStationReferences;
        for (const ProjectIndexDiagnostic &diagnostic : snapshot.diagnostics) {
            if (diagnostic.kind == ProjectIndexDiagnosticKind::UnknownStationReference) {
                unknownStationReferences.append(diagnostic.referencedName);
            }
        }

        QVERIFY(!unknownStationReferences.contains(QStringLiteral("1")));
        QVERIFY(!unknownStationReferences.contains(QStringLiteral("2")));
        QVERIFY(!unknownStationReferences.contains(QStringLiteral("3")));
        QCOMPARE(unknownStationReferences.count(QStringLiteral("missing")), 1);
        QCOMPARE(unknownStationReferences.count(QStringLiteral("1@cave")), 1);
    }

    void reportsMapItemsThatDoNotExistWhateverTheirName()
    {
        QTemporaryDir tempDir;
        QVERIFY(tempDir.isValid());

        QDir projectDir(tempDir.path());
        QVERIFY(projectDir.mkpath(QStringLiteral("maps")));
        QVERIFY(writeTextFile(projectDir.filePath(QStringLiteral("root.th")),
                              QStringLiteral(
                                  "survey top\n"
                                  "  survey branch\n"
                                  "  endsurvey branch\n"
                                  "  input maps/map.th2\n"
                                  "  map plan\n"
                                  "    plan1\n"
                                  "    PlanMissing2\n"
                                  "  endmap\n"
                                  "  map whole\n"
                                  "    plan\n"
                                  "    WholeMissing\n"
                                  "  endmap\n"
                                  "  map bySurvey\n"
                                  "    branch\n"
                                  "  endmap\n"
                                  "  map suffixed\n"
                                  "    missing.s\n"
                                  "  endmap\n"
                                  "endsurvey top\n")));
        QVERIFY(writeTextFile(projectDir.filePath(QStringLiteral("maps/map.th2")),
                              QStringLiteral(
                                  "scrap plan1\n"
                                  "endscrap\n")));

        QString errorMessage;
        const ProjectIndexSnapshot snapshot =
            ProjectStructureIndex::scanProjectIndex(projectDir.path(), &errorMessage);
        QVERIFY2(errorMessage.isEmpty(), qPrintable(errorMessage));

        QStringList unknownMapItems;
        QStringList unknownMapScraps;
        for (const ProjectIndexDiagnostic &diagnostic : snapshot.diagnostics) {
            QVERIFY2(diagnostic.kind != ProjectIndexDiagnosticKind::MixedMapAndScrapReferences,
                     "A missing map item should not count as map or scrap content.");
            if (diagnostic.kind == ProjectIndexDiagnosticKind::UnknownMapItemReference) {
                unknownMapItems.append(QStringLiteral("%1:%2").arg(diagnostic.referencedName).arg(diagnostic.lineNumber));
            } else if (diagnostic.kind == ProjectIndexDiagnosticKind::UnknownMapScrapReference) {
                unknownMapScraps.append(diagnostic.referencedName);
            }
        }

        unknownMapItems.sort();
        QCOMPARE(unknownMapItems, QStringList({QStringLiteral("PlanMissing2:7"), QStringLiteral("WholeMissing:11")}));
        QCOMPARE(unknownMapScraps, QStringList({QStringLiteral("missing.s")}));
    }

    void reportsMapContentTherionRejects()
    {
        QTemporaryDir tempDir;
        QVERIFY(tempDir.isValid());

        QDir projectDir(tempDir.path());
        QVERIFY(projectDir.mkpath(QStringLiteral("maps")));
        QVERIFY(writeTextFile(projectDir.filePath(QStringLiteral("root.th")),
                              QStringLiteral(
                                  "survey top\n"
                                  "  survey branch\n"
                                  "  endsurvey branch\n"
                                  "  input maps/map.th2\n"
                                  "  map mixed\n"
                                  "    plan1\n"
                                  "    branch\n"
                                  "  endmap\n"
                                  "  map objects\n"
                                  "    plan1\n"
                                  "    wall1\n"
                                  "  endmap\n"
                                  "  map empty\n"
                                  "  endmap\n"
                                  "  map previews\n"
                                  "    preview above mixed\n"
                                  "  endmap\n"
                                  "  map syntax\n"
                                  "    plan1 extra\n"
                                  "    plan1 [1 x m] above\n"
                                  "    plan1 [1 2 m] Above\n"
                                  "    preview none mixed\n"
                                  "  endmap\n"
                                  "  map surveyOption -survey nowhere\n"
                                  "    plan1\n"
                                  "  endmap\n"
                                  "  map good -survey branch\n"
                                  "    plan1 [1 2 m] none\n"
                                  "    preview below mixed\n"
                                  "  endmap\n"
                                  "endsurvey top\n")));
        QVERIFY(writeTextFile(projectDir.filePath(QStringLiteral("maps/map.th2")),
                              QStringLiteral(
                                  "scrap plan1\n"
                                  "line wall -id wall1\n"
                                  "  0 0\n"
                                  "  1 1\n"
                                  "endline\n"
                                  "endscrap\n")));

        QString errorMessage;
        const ProjectIndexSnapshot snapshot =
            ProjectStructureIndex::scanProjectIndex(projectDir.path(), &errorMessage);
        QVERIFY2(errorMessage.isEmpty(), qPrintable(errorMessage));

        QStringList findings = diagnosticSummaries(snapshot.diagnostics);
        findings.sort();
        QStringList expected = {
            QStringLiteral("mixed:branch:7"),
            QStringLiteral("invalid-object:wall1:11"),
            QStringLiteral("empty:empty:13"),
            QStringLiteral("only-previews:previews:15"),
            QStringLiteral("invalid-item:plan1:19"),
            QStringLiteral("invalid-shift:[1 x m]:20"),
            QStringLiteral("preview-type:Above:21"),
            QStringLiteral("preview-type:none:22"),
            QStringLiteral("survey:nowhere:24"),
        };
        expected.sort();
        QCOMPARE(findings, expected);
    }

    void readsMapItemShiftsOnlyWithMapsOffset()
    {
        QTemporaryDir tempDir;
        QVERIFY(tempDir.isValid());

        QDir projectDir(tempDir.path());
        QVERIFY(writeTextFile(projectDir.filePath(QStringLiteral("thconfig")),
                              QStringLiteral(
                                  "source root.th\n"
                                  "maps-offset off\n")));
        QVERIFY(writeTextFile(projectDir.filePath(QStringLiteral("root.th")),
                              QStringLiteral(
                                  "survey top\n"
                                  "  input map.th2\n"
                                  "  map plan\n"
                                  "    plan1 [1 x m] Above\n"
                                  "    plan1 extra\n"
                                  "  endmap\n"
                                  "endsurvey top\n")));
        QVERIFY(writeTextFile(projectDir.filePath(QStringLiteral("map.th2")),
                              QStringLiteral(
                                  "scrap plan1\n"
                                  "endscrap\n")));

        QString errorMessage;
        const ProjectIndexSnapshot snapshot =
            ProjectStructureIndex::scanProjectIndex(projectDir.path(), &errorMessage);
        QVERIFY2(errorMessage.isEmpty(), qPrintable(errorMessage));

        QCOMPARE(diagnosticSummaries(snapshot.diagnostics), QStringList({QStringLiteral("invalid-item:plan1:5")}));
    }

    void reportsMapProjectionsAndRecursionTherionRejects()
    {
        QTemporaryDir tempDir;
        QVERIFY(tempDir.isValid());

        QDir projectDir(tempDir.path());
        QVERIFY(writeTextFile(projectDir.filePath(QStringLiteral("root.th")),
                              QStringLiteral(
                                  "survey top\n"
                                  "  input map.th2\n"
                                  "  map mP\n"
                                  "    sP\n"
                                  "  endmap\n"
                                  "  map mE\n"
                                  "    sE\n"
                                  "  endmap\n"
                                  "  map scraps\n"
                                  "    sP\n"
                                  "    sE\n"
                                  "  endmap\n"
                                  "  map explicit -projection extended\n"
                                  "    sP\n"
                                  "  endmap\n"
                                  "  map maps\n"
                                  "    mP\n"
                                  "    mE\n"
                                  "  endmap\n"
                                  "  map self\n"
                                  "    self\n"
                                  "  endmap\n"
                                  "  map loopA\n"
                                  "    loopB\n"
                                  "  endmap\n"
                                  "  map loopB\n"
                                  "    loopA\n"
                                  "  endmap\n"
                                  "  map angles\n"
                                  "    sV\n"
                                  "    sV2\n"
                                  "  endmap\n"
                                  "  map indexed\n"
                                  "    sP\n"
                                  "    sA\n"
                                  "  endmap\n"
                                  "  map alias -proj plan\n"
                                  "    sP\n"
                                  "    sDefault\n"
                                  "  endmap\n"
                                  "  map units -projection [elevation 315 deg]\n"
                                  "    sV\n"
                                  "  endmap\n"
                                  "  map mixed\n"
                                  "    sP\n"
                                  "    mE\n"
                                  "  endmap\n"
                                  "endsurvey top\n")));
        QVERIFY(writeTextFile(projectDir.filePath(QStringLiteral("map.th2")),
                              QStringLiteral(
                                  "scrap sP -projection plan\n"
                                  "endscrap\n"
                                  "scrap sDefault\n"
                                  "endscrap\n"
                                  "scrap sE -proj extended\n"
                                  "endscrap\n"
                                  "scrap sV -projection [elevation 315]\n"
                                  "endscrap\n"
                                  "scrap sV2 -projection [elevation 315.0]\n"
                                  "endscrap\n"
                                  "scrap sA -projection plan:a\n"
                                  "endscrap\n")));

        QString errorMessage;
        const ProjectIndexSnapshot snapshot =
            ProjectStructureIndex::scanProjectIndex(projectDir.path(), &errorMessage);
        QVERIFY2(errorMessage.isEmpty(), qPrintable(errorMessage));

        QStringList findings = diagnosticSummaries(snapshot.diagnostics);
        // Which map of the loop is reported depends on where the walk starts; it is reported once.
        const int loopFindings = findings.removeAll(QStringLiteral("recursive:loopA:27"))
            + findings.removeAll(QStringLiteral("recursive:loopB:24"));
        QCOMPARE(loopFindings, 1);
        findings.sort();
        QStringList expected = {
            QStringLiteral("scrap-projection:sE:11"),
            QStringLiteral("scrap-projection:sP:14"),
            QStringLiteral("map-projection:mE:18"),
            QStringLiteral("recursive:self:21"),
            QStringLiteral("scrap-projection:sV2:31"),
            QStringLiteral("scrap-projection:sA:35"),
            QStringLiteral("mixed:mE:46"),
        };
        expected.sort();
        QCOMPARE(findings, expected);
    }

    void reportsShiftsSurveysAndPreviewsTherionRejects()
    {
        QTemporaryDir tempDir;
        QVERIFY(tempDir.isValid());

        QDir projectDir(tempDir.path());
        QVERIFY(writeTextFile(projectDir.filePath(QStringLiteral("root.th")),
                              QStringLiteral(
                                  "survey top\n"
                                  "  survey branch\n"
                                  "  endsurvey branch\n"
                                  "  input map.th2\n"
                                  "  map mP\n"
                                  "    sP\n"
                                  "  endmap\n"
                                  "  map mE\n"
                                  "    sE\n"
                                  "  endmap\n"
                                  "  map firstShift\n"
                                  "    sP [1 2 m] above\n"
                                  "  endmap\n"
                                  "  map laterShift\n"
                                  "    sP\n"
                                  "    sP2 [0 0 m] none\n"
                                  "  endmap\n"
                                  "  map surveyFirst\n"
                                  "    branch\n"
                                  "  endmap\n"
                                  "  map surveyPlan -projection plan\n"
                                  "    branch\n"
                                  "  endmap\n"
                                  "  map surveyNone -projection none\n"
                                  "    branch\n"
                                  "  endmap\n"
                                  "  map surveyLater\n"
                                  "    mP\n"
                                  "    branch\n"
                                  "  endmap\n"
                                  "  map mN\n"
                                  "    sN\n"
                                  "  endmap\n"
                                  "  map surveyAfterNone\n"
                                  "    mN\n"
                                  "    branch\n"
                                  "  endmap\n"
                                  "  map previews\n"
                                  "    sP\n"
                                  "    preview above nothing\n"
                                  "    preview above sE\n"
                                  "    preview above branch\n"
                                  "    preview above mE\n"
                                  "    preview below mP\n"
                                  "  endmap\n"
                                  "  map shiftedMaps\n"
                                  "    mP [1 2 m] above\n"
                                  "    mP [3 4 m] below\n"
                                  "  endmap\n"
                                  "endsurvey top\n")));
        QVERIFY(writeTextFile(projectDir.filePath(QStringLiteral("map.th2")),
                              QStringLiteral(
                                  "scrap sP -projection plan\n"
                                  "endscrap\n"
                                  "scrap sP2\n"
                                  "endscrap\n"
                                  "scrap sE -projection extended\n"
                                  "endscrap\n"
                                  "scrap sN -projection none\n"
                                  "endscrap\n")));

        QString errorMessage;
        const ProjectIndexSnapshot snapshot =
            ProjectStructureIndex::scanProjectIndex(projectDir.path(), &errorMessage);
        QVERIFY2(errorMessage.isEmpty(), qPrintable(errorMessage));

        QStringList findings = diagnosticSummaries(snapshot.diagnostics);
        findings.sort();
        QStringList expected = {
            QStringLiteral("shifted:sP2:16"),
            QStringLiteral("no-projection:branch:19"),
            QStringLiteral("survey-projection:branch:25"),
            QStringLiteral("survey-projection:branch:36"),
            QStringLiteral("unknown-item:nothing:40"),
            QStringLiteral("preview-not-map:sE:41"),
            QStringLiteral("preview-not-map:branch:42"),
            QStringLiteral("map-projection:mE:43"),
        };
        expected.sort();
        QCOMPARE(findings, expected);
    }

private:
    static QStringList diagnosticSummaries(const QVector<ProjectIndexDiagnostic> &diagnostics)
    {
        static const QHash<ProjectIndexDiagnosticKind, QString> labels = {
            {ProjectIndexDiagnosticKind::MixedMapAndScrapReferences, QStringLiteral("mixed")},
            {ProjectIndexDiagnosticKind::InvalidMapObject, QStringLiteral("invalid-object")},
            {ProjectIndexDiagnosticKind::EmptyMap, QStringLiteral("empty")},
            {ProjectIndexDiagnosticKind::MapWithOnlyPreviews, QStringLiteral("only-previews")},
            {ProjectIndexDiagnosticKind::InvalidMapItem, QStringLiteral("invalid-item")},
            {ProjectIndexDiagnosticKind::InvalidMapShift, QStringLiteral("invalid-shift")},
            {ProjectIndexDiagnosticKind::UnsupportedMapPreviewType, QStringLiteral("preview-type")},
            {ProjectIndexDiagnosticKind::InvalidMapSurveyReference, QStringLiteral("survey")},
            {ProjectIndexDiagnosticKind::RecursiveMapReference, QStringLiteral("recursive")},
            {ProjectIndexDiagnosticKind::IncompatibleScrapProjection, QStringLiteral("scrap-projection")},
            {ProjectIndexDiagnosticKind::IncompatibleMapProjection, QStringLiteral("map-projection")},
            {ProjectIndexDiagnosticKind::ShiftedScrap, QStringLiteral("shifted")},
            {ProjectIndexDiagnosticKind::NoProjectionForSurvey, QStringLiteral("no-projection")},
            {ProjectIndexDiagnosticKind::UnsupportedSurveyProjection, QStringLiteral("survey-projection")},
            {ProjectIndexDiagnosticKind::PreviewNotMap, QStringLiteral("preview-not-map")},
            {ProjectIndexDiagnosticKind::UnknownMapItemReference, QStringLiteral("unknown-item")},
        };
        QStringList summaries;
        for (const ProjectIndexDiagnostic &diagnostic : diagnostics) {
            summaries.append(QStringLiteral("%1:%2:%3")
                                 .arg(labels.value(diagnostic.kind, QStringLiteral("other")),
                                      diagnostic.referencedName)
                                 .arg(diagnostic.lineNumber));
        }
        return summaries;
    }

    void indexesJoinCommandsAndNoSurveyLegs()
    {
        QTemporaryDir tempDir;
        QVERIFY(tempDir.isValid());
        QDir projectDir(tempDir.path());
        const QString centreline = QStringLiteral("  centreline\n"
                                                  "    data normal from to length compass clino\n"
                                                  "    1 2 1 0 0\n"
                                                  "  endcentreline\n");
        QVERIFY(writeTextFile(projectDir.filePath(QStringLiteral("root.th")),
                              QStringLiteral("survey top\n"
                                             "survey a\n"
                                             "  input a.th2\n")
                                  + centreline
                                  + QStringLiteral("endsurvey a\n"
                                                   "survey b\n"
                                                   "  input b.th2\n")
                                  + centreline
                                  + QStringLiteral("endsurvey b\n"
                                                   "centreline\n"
                                                   "  data nosurvey from to\n"
                                                   "  2@a 1@b\n"
                                                   "  2@a 1@a\n"
                                                   "endcentreline\n"
                                                   "join sa@a sb@b -count 2\n"
                                                   "join w1@a:end w2@b:0\n"
                                                   "join sa@a sa2@a\n"
                                                   "endsurvey top\n")));
        QVERIFY(writeTextFile(projectDir.filePath(QStringLiteral("a.th2")),
                              QStringLiteral("scrap sa -projection plan\n"
                                             "point 0 0 station -name 2\n"
                                             "line wall -id w1\n"
                                             "  0 0\n"
                                             "  10 0\n"
                                             "endline\n"
                                             "endscrap\n"
                                             "scrap sa2 -projection plan\n"
                                             "point 0 0 station -name 1\n"
                                             "endscrap\n")));
        QVERIFY(writeTextFile(projectDir.filePath(QStringLiteral("b.th2")),
                              QStringLiteral("scrap sb -projection plan\n"
                                             "point 0 0 station -name 1\n"
                                             "line wall -id w2\n"
                                             "  0 0\n"
                                             "  5 5\n"
                                             "endline\n"
                                             "endscrap\n")));

        QString errorMessage;
        const ProjectIndexSnapshot snapshot = ProjectStructureIndex::scanProjectIndex(projectDir.path(), &errorMessage);
        QVERIFY2(errorMessage.isEmpty(), qPrintable(errorMessage));

        // The cross-survey nosurvey leg is a link like an equate; the same-survey leg is not.
        QCOMPARE(snapshot.equateLinks.size(), 1);
        const ProjectEquateLink &leg = snapshot.equateLinks.first();
        QCOMPARE(leg.kind, ProjectStationLinkKind::NoSurvey);
        QCOMPARE(leg.stations.at(0).reference, QStringLiteral("2@a"));
        QCOMPARE(leg.stations.at(1).reference, QStringLiteral("1@b"));
        QVERIFY(leg.stations.at(0).resolved && leg.stations.at(1).resolved);
        const QVector<ProjectStationDrawingPoint> stationA =
            snapshot.stationDrawingPointsByStationKey.value(leg.stations.at(0).stationKey);
        const QVector<ProjectStationDrawingPoint> stationB =
            snapshot.stationDrawingPointsByStationKey.value(leg.stations.at(1).stationKey);
        QCOMPARE(stationA.size(), 1);
        QCOMPARE(stationB.size(), 1);
        QVERIFY(!stationA.first().scrapObjectId.isEmpty());
        // Every station point of every scrap is kept for fitting, equated or not (sa2 draws 1@a only).
        QCOMPARE(snapshot.stationPointsByScrapObjectId.size(), 3);
        QCOMPARE(snapshot.stationPointsByScrapObjectId.value(stationA.first().scrapObjectId).size(), 1);
        QCOMPARE(snapshot.stationPointsByScrapObjectId.value(stationA.first().scrapObjectId).first().stationKey,
                 leg.stations.at(0).stationKey);
        // Therion's SQL export names the station's survey innermost first, like the index.
        QCOMPARE(ProjectStructureIndex::stationKey(QStringLiteral("2"), QStringLiteral("A.Top")),
                 leg.stations.at(0).stationKey);
        QVERIFY(stationA.first().scrapObjectId != stationB.first().scrapObjectId);

        QCOMPARE(snapshot.joinCommands.size(), 3);
        const ProjectJoinCommand &scrapJoin = snapshot.joinCommands.at(0);
        QCOMPARE(scrapJoin.mode, ProjectJoinMode::Scraps);
        QCOMPARE(scrapJoin.count, 2);
        QCOMPARE(scrapJoin.items.size(), 2);
        QCOMPARE(scrapJoin.items.at(0).kind, ProjectStructureEntryKind::Scrap);
        // Join items name the same scraps that draw the linked stations, so equates and joins can be matched.
        QCOMPARE(scrapJoin.items.at(0).scrapObjectId, stationA.first().scrapObjectId);
        QCOMPARE(scrapJoin.items.at(1).scrapObjectId, stationB.first().scrapObjectId);

        const ProjectJoinCommand &lineJoin = snapshot.joinCommands.at(1);
        QCOMPARE(lineJoin.mode, ProjectJoinMode::PointsAndLines);
        QCOMPARE(lineJoin.count, 0);
        QCOMPARE(lineJoin.items.at(0).kind, ProjectStructureEntryKind::Line);
        QCOMPARE(lineJoin.items.at(0).linePointMark, QStringLiteral("end"));
        QCOMPARE(lineJoin.items.at(1).linePointMark, QStringLiteral("0"));
        QCOMPARE(lineJoin.items.at(0).scrapObjectId, stationA.first().scrapObjectId);
        QCOMPARE(lineJoin.items.at(1).scrapObjectId, stationB.first().scrapObjectId);

        const ProjectJoinCommand &sameSurveyJoin = snapshot.joinCommands.at(2);
        QCOMPARE(sameSurveyJoin.mode, ProjectJoinMode::Scraps);
        QCOMPARE(sameSurveyJoin.items.at(0).namespacePath, sameSurveyJoin.items.at(1).namespacePath);

        // sa and sb are joined both as scraps and by walls: one warning on each join line, at the `join` keyword.
        QCOMPARE(snapshot.joinRuleViolations.size(), 1);
        QVector<ProjectIndexDiagnostic> ruleDiagnostics;
        for (const ProjectIndexDiagnostic &diagnostic : snapshot.diagnostics) {
            if (diagnostic.kind == ProjectIndexDiagnosticKind::MixedJoinKinds) {
                ruleDiagnostics.append(diagnostic);
            }
        }
        QCOMPARE(ruleDiagnostics.size(), 2);
        QCOMPARE(ruleDiagnostics.at(0).lineNumber, scrapJoin.lineNumber);
        QCOMPARE(ruleDiagnostics.at(1).lineNumber, lineJoin.lineNumber);
        QCOMPARE(ruleDiagnostics.at(0).columnNumber, 1);
        QCOMPARE(ruleDiagnostics.at(0).columnLength, 4);
        QCOMPARE(ruleDiagnostics.at(0).referencedName, QStringLiteral("sa ~ sb"));
        QCOMPARE(ruleDiagnostics.at(0).candidateCount, 2);
    }

    void normalizesScrapProjectionNames()
    {
        QCOMPARE(normalizedScrapProjection({}), QStringLiteral("plan"));
        QCOMPARE(normalizedScrapProjection(QStringLiteral("Plan").split(QLatin1Char(' '))), QStringLiteral("plan"));
        QCOMPARE(normalizedScrapProjection(QStringLiteral("elevation  315").split(QLatin1Char(' '))), QStringLiteral("elevation 315"));
        QCOMPARE(normalizedScrapProjection(QStringLiteral("elevation 90 deg").split(QLatin1Char(' '))), QStringLiteral("elevation 90"));
        QCOMPARE(normalizedScrapProjection(QStringLiteral("elevation 100 grad").split(QLatin1Char(' '))), QStringLiteral("elevation 100 grad"));
        QCOMPARE(normalizedScrapProjection(QStringLiteral("elevation").split(QLatin1Char(' '))), QStringLiteral("elevation"));
    }

    void indexesCrossSurveyEquateLinksAndStationDrawings()
    {
        QTemporaryDir tempDir;
        QVERIFY(tempDir.isValid());

        QDir projectDir(tempDir.path());
        const QString centreline = QStringLiteral(
            "  centreline\n"
            "    data normal from to length compass clino\n"
            "    %1 %2 1 0 0\n"
            "%3"
            "  endcentreline\n");
        QVERIFY(writeTextFile(projectDir.filePath(QStringLiteral("root.th")),
                              QStringLiteral("survey top\n"
                                             "survey a\n"
                                             "  input a.th2\n")
                                  + centreline.arg(QStringLiteral("1"), QStringLiteral("2"),
                                                   QStringLiteral("    equate 1 2\n"))
                                  + QStringLiteral("endsurvey a\n"
                                                   "survey b\n"
                                                   "  input b.th2\n")
                                  + centreline.arg(QStringLiteral("1"), QStringLiteral("2"), QString())
                                  + QStringLiteral("endsurvey b\n"
                                                   "survey e -namespace off\n"
                                                   "  input e.th2\n")
                                  + centreline.arg(QStringLiteral("9"), QStringLiteral("10"), QString())
                                  + QStringLiteral("endsurvey e\n"
                                                   "equate 2@a 1@b\n"
                                                   "#equate 1@a 2@b\n"
                                                   "equate 9 1@a 2@b\n"
                                                   "endsurvey top\n")));
        QVERIFY(writeTextFile(projectDir.filePath(QStringLiteral("a.th2")),
                              QStringLiteral("scrap sa -projection plan\n"
                                             "point 0 0 station -name 2\n"
                                             "point 5 0 station -name 1\n"
                                             "endscrap\n"
                                             "scrap sae -projection [elevation 315]\n"
                                             "point 0 0 station -name 2\n"
                                             "endscrap\n")));
        QVERIFY(writeTextFile(projectDir.filePath(QStringLiteral("b.th2")),
                              QStringLiteral("scrap sb\n"
                                             "point 0 0 station -name 1\n"
                                             "point 1 1 station -name 2\n"
                                             "endscrap\n")));
        QVERIFY(writeTextFile(projectDir.filePath(QStringLiteral("e.th2")),
                              QStringLiteral("scrap se -projection plan\n"
                                             "point 0 0 station -name 9\n"
                                             "point 1 1 station -name 10\n"
                                             "endscrap\n")));

        QString errorMessage;
        const ProjectIndexSnapshot snapshot =
            ProjectStructureIndex::scanProjectIndex(projectDir.path(), &errorMessage);
        QVERIFY2(errorMessage.isEmpty(), qPrintable(errorMessage));

        // The same-survey and commented-out equates are not cross-survey links.
        QCOMPARE(snapshot.equateLinks.size(), 2);
        const ProjectEquateLink &pair = snapshot.equateLinks.at(0);
        QCOMPARE(pair.lineNumber, 24);
        QCOMPARE(pair.stations.size(), 2);
        QCOMPARE(pair.stations.at(0).reference, QStringLiteral("2@a"));
        QCOMPARE(pair.stations.at(0).namespacePath, QStringLiteral("a.top"));
        QVERIFY(pair.stations.at(0).resolved);
        QVERIFY(pair.stations.at(1).resolved);

        const ProjectEquateLink &group = snapshot.equateLinks.at(1);
        QCOMPARE(group.stations.size(), 3);
        QCOMPARE(group.stations.at(0).reference, QStringLiteral("9"));
        QCOMPARE(group.stations.at(0).namespacePath, QStringLiteral("top"));
        QVERIFY(group.stations.at(0).resolved);

        const QVector<ProjectStationDrawingPoint> stationTwoA =
            snapshot.stationDrawingPointsByStationKey.value(pair.stations.at(0).stationKey);
        QCOMPARE(stationTwoA.size(), 2);
        QCOMPARE(stationTwoA.at(0).scrapName, QStringLiteral("sa"));
        QCOMPARE(stationTwoA.at(0).surveyName, QStringLiteral("a"));
        QCOMPARE(stationTwoA.at(0).projection, QStringLiteral("plan"));
        QCOMPARE(stationTwoA.at(0).lineNumber, 2);
        QCOMPARE(stationTwoA.at(1).projection, QStringLiteral("elevation 315"));

        const QVector<ProjectStationDrawingPoint> stationOneB =
            snapshot.stationDrawingPointsByStationKey.value(pair.stations.at(1).stationKey);
        QCOMPARE(stationOneB.size(), 1);
        QCOMPARE(stationOneB.at(0).projection, QStringLiteral("plan"));

        const QVector<ProjectStationDrawingPoint> stationNine =
            snapshot.stationDrawingPointsByStationKey.value(group.stations.at(0).stationKey);
        QCOMPARE(stationNine.size(), 1);
        QCOMPARE(stationNine.at(0).surveyName, QStringLiteral("e"));

        // Station 10 is drawn but not equated, so it is not indexed as a join drawing point.
        for (const QVector<ProjectStationDrawingPoint> &points : snapshot.stationDrawingPointsByStationKey) {
            for (const ProjectStationDrawingPoint &point : points) {
                QVERIFY(!(point.scrapName == QStringLiteral("se") && point.lineNumber == 3));
            }
        }
    }

    void resolvesObjectsThroughNamespaceOffSurveyName()
    {
        QTemporaryDir tempDir;
        QVERIFY(tempDir.isValid());
        QDir projectDir(tempDir.path());
        // `ent` shares the `cave` namespace, but Therion still names its objects `sp1@ent.cave`.
        QVERIFY(writeTextFile(projectDir.filePath(QStringLiteral("root.th")),
                              QStringLiteral("survey cave\n"
                                             "survey ent -namespace off\n"
                                             "  input ent.th2\n"
                                             "  map entm\n"
                                             "    sp1\n"
                                             "  endmap\n"
                                             "endsurvey ent\n"
                                             "survey b\n"
                                             "  input b.th2\n"
                                             "endsurvey b\n"
                                             "map cavem\n"
                                             "  entm@ent\n"
                                             "endmap\n"
                                             "join sp1@ent sb@b\n"
                                             "join sp1 sb@b\n"
                                             "join nope@ent sb@b\n"
                                             "endsurvey cave\n")));
        QVERIFY(writeTextFile(projectDir.filePath(QStringLiteral("ent.th2")),
                              QStringLiteral("scrap sp1\nendscrap\n")));
        QVERIFY(writeTextFile(projectDir.filePath(QStringLiteral("b.th2")),
                              QStringLiteral("scrap sb\nendscrap\n")));

        QString errorMessage;
        const ProjectIndexSnapshot snapshot = ProjectStructureIndex::scanProjectIndex(projectDir.path(), &errorMessage);
        QVERIFY2(errorMessage.isEmpty(), qPrintable(errorMessage));

        // `sp1@ent` and the unqualified `sp1` resolve; only the genuinely missing object is reported.
        QStringList unknownJoins;
        QStringList unknownMapReferences;
        for (const ProjectIndexDiagnostic &diagnostic : snapshot.diagnostics) {
            if (diagnostic.kind == ProjectIndexDiagnosticKind::UnknownJoinReference) {
                unknownJoins.append(diagnostic.referencedName);
            } else if (diagnostic.kind == ProjectIndexDiagnosticKind::UnknownMapReference
                       || diagnostic.kind == ProjectIndexDiagnosticKind::UnknownMapScrapReference) {
                unknownMapReferences.append(diagnostic.referencedName);
            }
        }
        QCOMPARE(unknownJoins, QStringList({QStringLiteral("nope@ent")}));
        QVERIFY(unknownMapReferences.isEmpty());

        // The map composed through the namespace-off survey name gains its child map.
        QString caveMapKey;
        QString entranceMapKey;
        for (const ProjectStructureEntry &entry : snapshot.entries) {
            if (entry.kind == ProjectStructureEntryKind::Map && entry.name == QStringLiteral("cavem")) {
                caveMapKey = ProjectStructureIndex::structureEntryNodeKey(entry);
            } else if (entry.kind == ProjectStructureEntryKind::Map && entry.name == QStringLiteral("entm")) {
                entranceMapKey = ProjectStructureIndex::structureEntryNodeKey(entry);
            }
        }
        QVERIFY(!caveMapKey.isEmpty() && !entranceMapKey.isEmpty());
        QVERIFY(snapshot.mapChildReferencesByMapKey.value(caveMapKey).contains(entranceMapKey));
    }

    void surveyFullNameMatchesTherion()
    {
        QTemporaryDir tempDir;
        QVERIFY(tempDir.isValid());
        QDir projectDir(tempDir.path());
        QVERIFY(writeTextFile(projectDir.filePath(QStringLiteral("root.th")),
                              QStringLiteral(
                                  "survey cave\n"
                                  "  survey inner\n"
                                  "  endsurvey\n"
                                  "  survey flat -namespace off\n"
                                  "  endsurvey\n"
                                  "endsurvey\n")));

        QString errorMessage;
        const ProjectIndexSnapshot snapshot =
            ProjectStructureIndex::scanProjectIndex(projectDir.path(), &errorMessage);
        QVERIFY2(errorMessage.isEmpty(), qPrintable(errorMessage));

        // Therion's .xtherion.dat names a -namespace off survey child.parent as well.
        QHash<QString, QString> fullNamesByName;
        for (const ProjectStructureEntry &entry : snapshot.entries) {
            if (entry.kind == ProjectStructureEntryKind::Survey) {
                fullNamesByName.insert(entry.name, ProjectStructureIndex::surveyFullName(entry));
            }
        }
        QCOMPARE(fullNamesByName.value(QStringLiteral("cave")), QStringLiteral("cave"));
        QCOMPARE(fullNamesByName.value(QStringLiteral("inner")), QStringLiteral("inner.cave"));
        QCOMPARE(fullNamesByName.value(QStringLiteral("flat")), QStringLiteral("flat.cave"));
    }
};

int runProjectStructureIndexQTest(int argc, char **argv)
{
    ProjectStructureIndexQTest test;
    return QTest::qExec(&test, argc, argv);
}

#include "ProjectStructureIndexQTest.moc"
