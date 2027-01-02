cmake_minimum_required(VERSION 3.16)

# Versão única do app — também lida pelo installer (qenna-writer.iss) via ISPP,
# pra não precisar bumpar em dois lugares.
# file(STRINGS) só é lido no configure — sem esse CONFIGURE_DEPENDS, um bump no
# VERSION não força reconfigure e "cmake --build" sozinho continua embutindo a
# versão antiga (cache velho), fazendo o UpdateChecker achar pra sempre que há
# atualização nova mesmo já estando na última.
set_property(DIRECTORY APPEND PROPERTY CMAKE_CONFIGURE_DEPENDS "${CMAKE_CURRENT_SOURCE_DIR}/VERSION")
file(STRINGS "${CMAKE_CURRENT_SOURCE_DIR}/VERSION" APP_VERSION_STRING)
string(STRIP "${APP_VERSION_STRING}" APP_VERSION_STRING)

project(qenna-writer VERSION ${APP_VERSION_STRING} LANGUAGES C CXX)
# Mac: a barra de título no tema (WindowChromeMac.mm) fala com o AppKit.
if(APPLE)
    enable_language(OBJCXX)
endif()

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_AUTOMOC ON)
set(CMAKE_AUTORCC ON)
set(CMAKE_AUTOUIC ON)

find_package(Qt6 6.8 REQUIRED COMPONENTS Core Gui Widgets Svg Multimedia Network TextToSpeech Qml LinguistTools)

# zlib: usada pelo ZipReader pra descompactar deflate cru (o que vive dentro de
# um .zip). O ZipWriter não precisa dela — comprime via qCompress, do Qt.
find_package(ZLIB QUIET)
if(NOT TARGET ZLIB::ZLIB)
    # O MinGW que acompanha o Qt guarda a zlib no sysroot do toolchain
    # (x86_64-w64-mingw32/{include,lib}), onde o FindZLIB do CMake não olha —
    # mas o compilador resolve "-lz" sozinho. Declaramos o alvo na mão em vez
    # de cravar caminho absoluto, que quebraria em outra máquina.
    message(STATUS "ZLIB: usando a do toolchain (-lz)")
    add_library(ZLIB::ZLIB INTERFACE IMPORTED)
    set_target_properties(ZLIB::ZLIB PROPERTIES INTERFACE_LINK_LIBRARIES z)
endif()

qt_standard_project_setup()

# Hunspell (corretor ortográfico) — compilado a partir de third_party/hunspell.
include(cmake/Hunspell.cmake)

# libmypaint (motor dos pincéis do Esboço da Lousa) — third_party/libmypaint.
include(cmake/LibMyPaint.cmake)

qt_add_executable(qenna-writer
    src/main.cpp
    src/A11y.cpp
    src/A11y.h
    src/PerfProbe.cpp
    src/CrashLogger.cpp
    src/CrashLogger.h
    src/MainWindow.cpp
    src/MainWindowGanchos.cpp
    src/MainWindowTrechos.cpp
    src/MainWindowTour.cpp
    src/MainWindow.h
    src/ExportPanel.cpp
    src/ExportPanel.h
    src/Exporter.cpp
    src/SheetPrint.cpp
    src/Exporter.h
    src/ZipWriter.cpp
    src/ZipWriter.h
    src/ZipReader.cpp
    src/ZipReader.h
    src/ThemePackage.cpp
    src/ThemePackage.h
    src/ThemeExportDialog.cpp
    src/ThemeExportDialog.h
    src/TopToolbar.cpp
    src/TopToolbarRibbon.cpp
    src/TopToolbarFind.cpp
    src/ThemeWelcome.cpp
    src/OnboardingTour.cpp
    src/LousaTips.cpp
    src/MainWindowToolTips.cpp
    src/ThemeWelcome.h
    src/OnboardingTour.h
    src/TopToolbar.h
    src/IconUtils.cpp
    src/IconUtils.h
    src/FontPickerPopup.cpp
    src/FontPickerPopup.h
    src/ImageInsertDialog.cpp
    src/ImageInsertDialog.h
    src/ImageOverlay.cpp
    src/EditorImages.cpp
    src/ImageOverlay.h
    src/EditorImages.h
    src/ProjectModel.cpp
    src/ProjectModel.h
    src/ProjectStorage.cpp
    src/ProjectImages.cpp
    src/ProjectStorage.h
    src/ProjectSaver.cpp
    src/ProjectSaver.h
    src/WordCounter.cpp
    src/WordCounter.h
    src/CounterPanelParts.cpp
    src/CounterPanelParts.h
    src/WordCountPanel.cpp
    src/DocTabs.cpp
    src/DocTabs.h
    src/WordCountPanel.h
    src/MiniCounterWidget.cpp
    src/MiniCounterWidget.h
    src/CounterFaceWidget.cpp
    src/CounterFaceWidget.h
    src/EbookReader.cpp
    src/EbookReader.h
    src/WordCounterCalendar.cpp
    src/WordCounterCalendar.h
    src/WritingStatsDialog.cpp
    src/WritingStatsDialog.h
    src/RefMenuPanel.cpp
    src/RefMenuPanel.h
    src/PensarioPanel.cpp
    src/PensarioPanel.h
    src/PensarioStyles.cpp
    src/PensarioDialogues.cpp
    src/NotesStore.cpp
    src/NotesStore.h
    src/NoteEditPopup.cpp
    src/NoteEditPopup.h
    src/NameGenerator.cpp
    src/NameGenerator.h
    src/GeoData.cpp
    src/GeoData.h
    src/MapView.cpp
    src/EarthRender.cpp
    src/EarthRender.h
    src/RealWorld.cpp
    src/RealWorld.h
    src/RealNewMap.cpp
    src/RealNewMap.h
    src/RealPanel.cpp
    src/RealPanel.h
    src/MapView.h
    src/MapPanel.cpp
    src/MapPanel.h
    src/MapPinsStore.cpp
    src/MapPinsStore.h
    src/FindBar.cpp
    src/FindBar.h
    src/GlobalSearchPanel.cpp
    src/GlobalSearchPanel.h
    src/ElementCreateDialog.cpp
    src/SilhouettePicker.cpp
    src/PageBackgroundUi.cpp
    src/PageBackgroundUi.h
    src/SilhouettePicker.h
    src/ElementCreateDialog.h
    src/ImageCropDialog.cpp
    src/ImageCropDialog.h
    src/PhotoOriginals.cpp
    src/PhotoOriginals.h
    src/ImageGenClient.cpp
    src/ImageGenClient.h
    src/CharacterImageGenService.cpp
    src/CharacterImageGenService.h
    src/CharacterImageGenDialog.cpp
    src/CharacterImageGenDialog.h
    src/ImageViewerDialog.cpp
    src/ImageViewerDialog.h
    src/ClickableImageLabel.cpp
    src/ClickableImageLabel.h
    src/GeneratedImageGallery.cpp
    src/GeneratedImageGallery.h
    src/MiraStyleStore.cpp
    src/MiraStyleStore.h
    src/MiraUserMemoryStore.cpp
    src/MiraUserMemoryStore.h
    src/AiGate.cpp
    src/AiGate.h
    src/MiraPersonalityDialog.cpp
    src/MiraPersonalityDialog.h
    src/ImageGalleryDialog.cpp
    src/ImageGalleryDialog.h
    src/ElementsPresentDialog.cpp
    src/ElementsPresentDialog.h
    src/ElementsStore.cpp
    src/ElementsStore.h
    src/CharacterDetector.cpp
    src/CharacterDetector.h
    src/DialogueLang.h
    src/DialogueDetector.cpp
    src/DialogueDetector.h
    src/DialogueStore.cpp
    src/DialogueStore.h
    src/PresenceUndoPopup.cpp
    src/PresenceUndoPopup.h
    src/DocCache.cpp
    src/DocCache.h
    src/EditorHost.cpp
    src/EditorHost.h
    src/LeftBar.cpp
    src/LeftBar.h
    src/LeftBarViews.cpp
    src/LeftBarViews.h
    src/RightBar.cpp
    src/RightBar.h
    src/Relevo.cpp
    src/Relevo.h
    src/DrawerListPanel.cpp
    src/DrawerListPanel.h
    src/DrawerListPanelStyles.cpp
    src/DrawerDocStyles.cpp
    src/DrawerTrash.cpp
    src/DrawerSelection.cpp
    src/ScriptCanvas.cpp
    src/ScriptTheme.cpp
    src/ScriptOverlay.cpp
    src/DrawerViews.cpp
    src/DrawerViews.h
    src/DrawerCreateDialog.cpp
    src/DrawerCreateDialog.h
    src/ManuscriptPanel.cpp
    src/ManuscriptPanel.h
    src/ManuscriptViews.cpp
    src/ManuscriptViews.h
    src/ManuscriptViews2.cpp
    src/ManuscriptViews2.h
    src/ManuscriptPanelStyles2.cpp
    src/GlossaryIndex.cpp
    src/GlossaryIndex.h
    src/GlossaryInText.cpp
    src/GlossaryInText.h
    src/PensarioGlossary.cpp
    src/MsVignette.cpp
    src/MsVignette.h
    src/MsVignetteCore.h
    src/MsVignetteLeva3.cpp
    src/MsVignetteLeva3.h
    src/MsCanvas.cpp
    src/MsCanvas.h
    src/PanelMotion.cpp
    src/PanelMotion.h
    src/SmoothCaret.cpp
    src/SmoothCaret.h
    src/ProjectDrawerPanel.cpp
    src/ProjectDrawerPanel.h
    src/OutlinePanel.cpp
    src/OutlinePanel.h
    src/OutlineViews.cpp
    src/OutlineTips.cpp
    src/OutlineViews.h
    src/ChapterStatsDialog.cpp
    src/ChapterStatsDialog.h
    src/SceneUtils.cpp
    src/SceneUtils.h
    src/VariationBar.cpp
    src/VariationBar.h
    src/SpellChecker.cpp
    src/SpellChecker.h
    src/SpellHighlighter.cpp
    src/SpellHighlighter.h
    src/NameAutocorrect.cpp
    src/NameAutocorrect.h
    src/SpellEditor.cpp
    src/SpellEditor.h
    src/Fountain.cpp
    src/Fountain.h
    src/ScreenplayBreakdown.cpp
    src/ScreenplayBreakdown.h
    src/ScreenplayCompleter.cpp
    src/ScreenplayCompleter.h
    src/ScreenplayFormat.cpp
    src/ScreenplayFormat.h
    src/SettingsPanel.cpp
    src/SettingsPanel.h
    src/AboutDialog.cpp
    src/AboutDialog.h
    src/WhatsNewDialog.cpp
    src/WhatsNewDialog.h
    src/SelectionPopup.cpp
    src/SelectionPopup.h
    src/CarouselViewport.cpp
    src/CarouselViewport.h
    src/MarkerStore.cpp
    src/MarkerStore.h
    src/MarkerPickPopup.cpp
    src/MarkerPickPopup.h
    src/MarkerHoverPopup.cpp
    src/MarkerHoverPopup.h
    src/Theme.cpp
    src/ThemeHistory.cpp
    src/Theme.h
    src/EditorLayout.cpp
    src/EditorLayout.h
    src/UiScale.cpp
    src/UiScale.h
    src/ScreenDefaults.cpp
    src/ScreenDefaults.h
    src/ThemesPanel.cpp
    src/ThemesPanel.h
    src/LoadingToast.cpp
    src/LoadingToast.h
    src/BackgroundOverlay.cpp
    src/AnimBackground.cpp
    src/AnimBackground.h
    src/AnimBackgroundCity.cpp
    src/AnimBackgroundEngines.h
    src/AnimKit.h
    src/AnimKit.cpp
    src/AnimLeva2a.cpp
    src/AnimLeva2b.cpp
    src/AnimLeva3.cpp
    src/AnimLeva4.cpp
    src/AnimLeva5.cpp
    src/AnimCityDepth.cpp
    src/AnimNeonDistrict.cpp
    src/AnimNature.cpp
    src/AnimDesert.cpp
    src/AnimCanvas.h
    src/AnimGenresA.cpp
    src/AnimGenresB.cpp
    src/AnimOceanDrive.cpp
    src/AnimLeva9.cpp
    src/Typist.cpp
    src/Typist.h
    src/TypistDesk.cpp
    src/TypistOverlay.cpp
    src/TypistOverlay.h
    src/TypistSound.cpp
    src/TypistSound.h
    src/BackgroundWidget.cpp
    src/BackgroundWidget.h
    src/ThemeEditorDialog.cpp
    src/ThemeEditorDialog.h
    src/ThemePreviewWidget.cpp
    src/ThemeScene.cpp
    src/ThemeScene.h
    src/PanelGlass.cpp
    src/LampChrome.cpp
    src/LampMenu.cpp
    src/MetalTexture.cpp
    src/PanelGlass.h
    src/LampChrome.h
    src/LampMenu.h
    src/MetalTexture.h
    src/ThemePreviewWidget.h
    src/ProjectInfoPanel.cpp
    src/ProjectInfoPanel.h
    src/ProjectInfoHover.cpp
    src/ProjectInfoHover.h
    src/CoverUtils.cpp
    src/CoverUtils.h
    src/BondTypes.cpp
    src/BondTypes.h
    src/BondsLayer.cpp
    src/BondsLayer.h
    src/BondPopup.cpp
    src/BondPopup.h
    src/BondViewPanel.cpp
    src/BondViewPanel.h
    src/AmbienceArt.cpp
    src/AmbienceArt.h
    src/AmbienceManager.cpp
    src/AmbienceManager.h
    src/AmbiencePanel.cpp
    src/AmbiencePanel.h
    src/GlossaryStore.cpp
    src/GlossaryStore.h
    src/AvatarUtils.cpp
    src/AvatarUtils.h
    src/DocPreview.cpp
    src/DocPreview.h
    src/DialogueChemistry.cpp
    src/DialogueChemistry.h
    src/StatsPanel.cpp
    src/StatsPanel.h
    src/StatsPartitura.cpp
    src/StatsPartitura.h
    src/GanchoStore.cpp
    src/GanchoStore.h
    src/GanchoPopup.cpp
    src/GanchoPopup.h
    src/GanchosPanel.cpp
    src/GanchosPanel.h
    src/GanchoFios.h
    src/GanchoDueStepper.h
    src/TrechoStore.cpp
    src/TrechoStore.h
    src/TrechoPopup.cpp
    src/TrechoPopup.h
    src/TrechosPanel.cpp
    src/TrechosPanel.h
    src/HelpPanel.cpp
    src/HelpPanel.h
    src/GlossaryAddPopup.cpp
    src/GlossaryAddPopup.h
    src/ConstrutorStore.cpp
    src/ConstrutorStore.h
    src/ConstrutorMentionAddPopup.cpp
    src/ConstrutorMentionAddPopup.h
    src/TerritorioStore.cpp
    src/TerritorioStore.h
    src/WorldStore.cpp
    src/WorldStore.h
    src/WorldSchema.cpp
    src/WorldSchema.h
    src/WorldCatalog.cpp
    src/WorldCatalog.h
    src/CriadorWindow.cpp
    src/CriadorMap.cpp
    src/CriadorGalaxy.cpp
    src/CriadorGalaxy.h
    src/CriadorStrip.cpp
    src/CriadorStripNear.cpp
    src/CriadorStripTools.cpp
    src/CriadorNearTools.cpp
    src/CriadorNearTools.h
    src/CriadorStrip.h
    src/CriadorTree.cpp
    src/CriadorTree.h
    src/CriadorWindowGalaxy.cpp
    src/CriadorWindowReal.cpp
    src/CriadorWindow.h
    src/CriadorMap.h
    src/WorldArticles.cpp
    src/WorldArticles.h
    src/ArticlePane.cpp
    src/ArticlePane.h
    src/SystemKit.cpp
    src/SystemKit.h
    src/SystemRulesPane.cpp
    src/SystemRulesPane.h
    src/CriadorWindowSystems.cpp
    src/CriadorWindowPaint.cpp
    src/WorldViews.cpp
    src/WorldViews.h
    src/WorldContentEditor.cpp
    src/WorldContentEditor.h
    src/TerritorioWindow.cpp
    src/TerritorioWindow.h
    src/TerritorioMentionAddPopup.cpp
    src/TerritorioMentionAddPopup.h
    src/MemoriesStore.cpp
    src/MemoriesStore.h
    src/DrawerQuickPopup.cpp
    src/DrawerQuickPopup.h
    src/NewProjectSheet.cpp
    src/NewProjectSheet.h
    src/QuickCover.cpp
    src/QuickCover.h
    src/CoverRings.cpp
    src/CoverRings.h
    src/QuickCoverWidgets.cpp
    src/QuickCoverWidgets.h
    src/CoverStage.cpp
    src/CoverStage.h
    src/CoverStudio.cpp
    src/CoverStudio.h
    src/QuickSavePopup.cpp
    src/WindowChrome.cpp
    src/WindowChrome.h
    src/QuickSavePopup.h
    src/UpdateBanner.cpp
    src/BugReports.cpp
    src/BugReportView.cpp
    src/Recados.cpp
    src/RecadosView.cpp
    src/UpdateBanner.h
    src/MemoryAddPopup.cpp
    src/MemoryAddPopup.h
    src/SystemFolderGuard.cpp
    src/SystemFolderGuard.h
    src/RenameService.cpp
    src/RenameService.h
    src/RenameDialog.cpp
    src/RenameDialog.h
    src/RepetitionDetector.cpp
    src/RepetitionDetector.h
    src/ReadAloudController.cpp
    src/ReadAloudController.h
    src/ReadAloudPanel.cpp
    src/ReadAloudPanel.h
    src/Thesaurus.cpp
    src/Thesaurus.h
    src/ThesaurusPopup.cpp
    src/ThesaurusPopup.h
    src/ThesaurusRanker.cpp
    src/ThesaurusRanker.h
    src/BackupService.cpp
    src/BackupService.h
    src/AnchorUtils.cpp
    src/AnchorUtils.h
    src/ToolbarGroupWidget.cpp
    src/ToolbarGroupWidget.h
    src/DialogueVoices.cpp
    src/DialogueVoices.h
    src/GrannaNotifier.cpp
    src/GrannaNotifier.h
    src/GrannaPickPopup.cpp
    src/GrannaPickPopup.h
    src/DocHeaderBar.cpp
    src/DocHeaderBar.h
    src/TrashService.cpp
    src/TrashService.h
    src/TrashDialog.cpp
    src/TrashDialog.h
    src/RemindersStore.cpp
    src/RemindersStore.h
    src/RemindersPanel.cpp
    src/RemindersPanel.h
    src/GroupBadge.cpp
    src/GroupBadge.h
    src/GroupPicker.cpp
    src/ProjectTags.cpp
    src/ProjectTags.h
    src/TagField.cpp
    src/TagField.h
    src/DocTagsPicker.cpp
    src/DocTagsPicker.h
    src/GroupPicker.h
    src/PovPicker.cpp
    src/PovPicker.h
    src/GroupsPanel.cpp
    src/GroupsPanel.h
    src/LousaScene.cpp
    src/LousaScene.h
    src/LousaView.cpp
    src/LousaView.h
    src/LibraryViews.cpp
    src/LibraryViews.h
    src/StackView.cpp
    src/StackView.h
    src/LousaPanel.cpp
    src/LousaPanel.h
    src/LousaDock.cpp
    src/LousaInk.cpp
    src/LousaInk.h
    src/LousaInkBar.cpp
    src/LousaInkBar.h
    src/SketchEngine.cpp
    src/SketchEngine.h
    src/SketchBrushes.cpp
    src/SketchBrushes.h
    src/SketchEditor.cpp
    src/SketchEditor.h
    src/LousaDock.h
    src/LousaStickers.cpp
    src/LousaStickers.h
    src/LousaActionBar.cpp
    src/LousaActionBar.h
    src/LousaExtras.cpp
    src/LousaExtras.h
    src/LousaCardIO.cpp
    src/LousaCardIO.h
    src/LousaNoteStyle.h
    src/MesaStore.cpp
    src/MesaStore.h
    src/RecentesFeed.cpp
    src/RecentesFeed.h
    src/MesaDesk.cpp
    src/MesaDesk.h
    src/MesaRecentes.cpp
    src/MesaTips.cpp
    src/MesaRecentes.h
    src/MesaPanel.cpp
    src/MesaPanel.h
    src/MainWindowMesa.cpp
    src/carto/CartoCore.cpp
    src/carto/CartoCore.h
    src/carto/CartoPaint.cpp
    src/carto/CartoPaint.h
    src/carto/CartoEdit.cpp
    src/carto/CartoEdit.h
    src/carto/CartoInfo.cpp
    src/carto/CartoInfo.h
    src/carto/CartoNames.cpp
    src/carto/CartoNames.h
    src/carto/CartoNameLang.cpp
    src/carto/CartoNameLang.h
    src/carto/CartoDoc.cpp
    src/carto/CartoDoc.h
    src/carto/CartoSprites.cpp
    src/carto/CartoSprites.h
    src/carto/CartoSpritesArts.cpp
    src/carto/CartoSpritesArts4.cpp
    src/carto/CartoSceneDeco.cpp
    src/carto/CartoSpritesKit.h
    src/carto/CartoScene.cpp
    src/carto/CartoScene.h
    src/carto/CartoStore.cpp
    src/carto/CartoStore.h
    src/carto/CartoIcons.cpp
    src/carto/CartoIcons.h
    src/carto/CartoCanvas.cpp
    src/carto/CartoGl.cpp
    src/carto/CartoCanvas.h
    src/carto/CartoCanvasTools.cpp
    src/carto/CartoCanvasExplore.cpp
    src/carto/CartoTint.cpp
    src/carto/CartoBuild.cpp
    src/carto/CartoBuild.h
    src/carto/CartoExplore.cpp
    src/galaxy/GalaxyCore.cpp
    src/galaxy/GalaxyCoreText.cpp
    src/galaxy/GalaxyTexture.cpp
    src/galaxy/GalaxyNames.cpp
    src/galaxy/GalaxyModels.cpp
    src/galaxy/GalaxyStructures.cpp
    src/galaxy/GalaxyViews.cpp
    src/galaxy/GalaxyPresets.cpp
    src/galaxy/GalaxyDoc.cpp
    src/galaxy/GalaxyDocIO.cpp
    src/galaxy/GalaxyCanvas.cpp
    src/galaxy/GalaxyCanvasArt.cpp
    src/galaxy/GalaxyBlackHole.cpp
    src/galaxy/GalaxyCanvasRegions.cpp
    src/galaxy/GalaxyCanvasTraffic.cpp
    src/galaxy/GalaxyCanvasTools.cpp
    src/galaxy/GalaxyWidgets.cpp
    src/galaxy/GalaxyGlobe.cpp
    src/galaxy/GalaxyGlobe.h
    src/galaxy/GalaxyPanel.cpp
    src/galaxy/GalaxyPanelBuild.cpp
    src/galaxy/GalaxyPanelLinks.cpp
    src/galaxy/GalaxyPanelPeek.cpp
    src/galaxy/GalaxyCanvasSpace.cpp
    src/galaxy/GalaxyHab.cpp
    src/galaxy/GalaxyCanvasHab.cpp
    src/galaxy/GalaxyPanelHab.cpp
    src/galaxy/GalaxyPanelRealm.cpp
    src/galaxy/GalaxyPanelProclaim.cpp
    src/galaxy/GalaxyProclaim.cpp
    src/galaxy/GalaxyPanelSide.cpp
    src/galaxy/GalaxyPanelDocs.cpp
    src/galaxy/GalaxyPanelEdit.cpp
    src/galaxy/GalaxyCaderno.cpp
    src/galaxy/GalaxyLivre.cpp
    src/galaxy/GalaxyLivreData.cpp
    src/galaxy/GalaxyLivreSide.cpp
    src/galaxy/GalaxyLivreLive.cpp
    src/galaxy/GalaxyLivreDraw.cpp
    src/galaxy/GalaxyLivreCompose.cpp
    src/galaxy/GalaxyLivreNew.cpp
    src/galaxy/GalaxyLivreSheet.cpp
    src/galaxy/GalaxyLivreMap.cpp
    src/galaxy/GalaxyOrganic.cpp
    src/galaxy/GalaxyNewGalaxy.cpp
    src/carto/CartoExplore.h
    src/carto/CartoAstrolabe.cpp
    src/carto/CartoAstrolabe.h
    src/carto/CartoRing.cpp
    src/carto/CartoRing.h
    src/carto/CartoPanelReal.cpp
    src/carto/CartoPanel.cpp
    src/carto/CartoPanel.h
    src/carto/CartoPanelDocks.cpp
    src/carto/CartoPanelUi.cpp
    src/carto/CartoTips.cpp
    src/carto/CartoCartela.cpp
    src/carto/CartoCartela.h
    src/carto/CartoNewMap.cpp
    src/carto/CartoNewMap.h
    src/carto/CartoImage.cpp
    src/carto/CartoImage.h
    src/LousaTypes.h
    src/CharacterSheetPanel.cpp
    src/CharacterSheetPanel.h
    src/SheetTemplatesStore.cpp
    src/SheetTemplatesStore.h
    src/MentionPopup.cpp
    src/MentionPopup.h
    src/TimelineTypes.h
    src/TimelineChrono.h
    src/TimelineScene.cpp
    src/TimelineScene.h
    src/TimelineView.cpp
    src/TimelineView.h
    src/TimelineEventItem.cpp
    src/TimelineEventItem.h
    src/TimelineConnItem.cpp
    src/TimelineConnItem.h
    src/TimelineEventPopup.cpp
    src/TimelineEventPopup.h
    src/TimelinePanel.cpp
    src/TimelineTips.cpp
    src/TimelinePanel.h
    src/TimelineBranchPopup.cpp
    src/TimelineBranchPopup.h
    src/ColorPopover.cpp
    src/ColorPopover.h
    src/TimelineTracksTypes.cpp
    src/TimelineTracksTypes.h
    src/TimelineTracksView.cpp
    src/TimelineTracksView.h
    src/SceneBreaks.cpp
    src/ColorVision.cpp
    src/BookSeams.cpp
    src/DropCap.cpp
    src/TypewriterMode.cpp
    src/EditorHostBook.cpp
    src/SceneBreaks.h
    src/ColorVision.h
    src/BookSeams.h
    src/DropCap.h
    src/TypewriterMode.h
    src/SheetDialog.cpp
    src/SheetDialog.h
    src/SheetDialogs.cpp
    src/SheetDialogs.h
    src/ChapterSheet.cpp
    src/ChapterSheet.h
    src/TimelineFillPanel.cpp
    src/TimelineFillPanel.h
    src/TimelineFillAssist.cpp
    src/TimelineFillAssist.h
    src/TimelineBraidView.cpp
    src/TimelineBraidView.h
    src/TimelineInspector.cpp
    src/TimelineInspector.h
    src/CardItem.cpp
    src/CardItem.h
    src/ConnectionItem.cpp
    src/ConnectionItem.h
    src/ZoneItem.cpp
    src/ZoneItem.h
    src/Quotes.cpp
    src/Quotes.h
    src/MainMenuDialog.cpp
    src/MainMenuDialog.h
    src/NewProjectFlow.cpp
    src/NewProjectFlow.h
    src/UpdateChecker.cpp
    src/UpdateChecker.h
    src/AIClient.cpp
    src/AIClient.h
    src/AISelectionChat.cpp
    src/AISelectionChat.h
    src/AIChatPanel.cpp
    src/AIChatPanel.h
    src/MiraPersonality.h
    resources/icons.qrc
    resources/geo.qrc
    resources/flags.qrc
    resources/brushes.qrc
    resources/silhouettes.qrc
    resources/whatsnew.qrc
    resources/fonts.qrc
    resources/scriptthemes.qrc
    resources/coverrings.qrc
    $<$<PLATFORM_ID:Windows>:resources/mira.rc>
)

# O Galaxy Maps gera a galáxia e pinta esferas e modelos pixel a pixel: otimizado mesmo no Debug
set_source_files_properties(src/galaxy/GalaxyBlackHole.cpp src/galaxy/GalaxyCanvasSpace.cpp src/galaxy/GalaxyCore.cpp src/galaxy/GalaxyTexture.cpp src/galaxy/GalaxyNames.cpp src/galaxy/GalaxyModels.cpp src/galaxy/GalaxyStructures.cpp src/galaxy/GalaxyViews.cpp src/galaxy/GalaxyPresets.cpp src/galaxy/GalaxyDoc.cpp src/galaxy/GalaxyCanvas.cpp src/galaxy/GalaxyCanvasArt.cpp src/galaxy/GalaxyCanvasRegions.cpp src/galaxy/GalaxyCanvasTraffic.cpp src/galaxy/GalaxyCanvasTools.cpp src/galaxy/GalaxyWidgets.cpp src/galaxy/GalaxyGlobe.cpp PROPERTIES COMPILE_OPTIONS "-O2")

# A Mesa pinta o veio da madeira pixel a pixel na primeira vez que abre
set_source_files_properties(src/MesaDesk.cpp PROPERTIES COMPILE_OPTIONS "-O2")
# O Estúdio da capa desfoca sombra e brilho pixel a pixel enquanto a pessoa arrasta
set_source_files_properties(src/QuickCover.cpp PROPERTIES COMPILE_OPTIONS "-O2")

# O planeta do Citadel é pintado pixel a pixel na montagem do tema: otimizado mesmo no Debug, senão trava ~1 s ao trocar de tema
set_source_files_properties(src/AnimGenresB.cpp PROPERTIES COMPILE_OPTIONS "-O2")
set_source_files_properties(src/AnimOceanDrive.cpp PROPERTIES COMPILE_OPTIONS "-O2")
set_source_files_properties(src/AnimLeva9.cpp PROPERTIES COMPILE_OPTIONS "-O2")
# Penina Typist: a máquina e a mesa são montadas em 3D a cada troca de tamanho, e o som é sintetizado
set_source_files_properties(src/Typist.cpp src/TypistDesk.cpp src/TypistSound.cpp PROPERTIES COMPILE_OPTIONS "-O2")
# O Mapa pinta milhões de pixels por quadro (gerador, pintor, pincéis): otimizado mesmo no Debug
set_source_files_properties(src/carto/CartoCore.cpp src/carto/CartoPaint.cpp src/carto/CartoEdit.cpp src/carto/CartoInfo.cpp src/carto/CartoNames.cpp src/carto/CartoSprites.cpp src/carto/CartoSpritesArts.cpp src/carto/CartoSpritesArts4.cpp src/carto/CartoScene.cpp
                            src/carto/CartoCanvas.cpp src/carto/CartoCanvasTools.cpp src/carto/CartoCanvasExplore.cpp src/carto/CartoTint.cpp src/carto/CartoDoc.cpp src/carto/CartoStore.cpp src/carto/CartoImage.cpp src/carto/CartoGl.cpp PROPERTIES COMPILE_OPTIONS "-O2")
# O Mapa-múndi pinta a Terra pixel a pixel a cada giro (EarthRender): otimizado mesmo no Debug
set_source_files_properties(src/MapView.cpp src/EarthRender.cpp PROPERTIES COMPILE_OPTIONS "-O2")

qt_add_translations(qenna-writer
    TS_FILES
        translations/qenna_pt_BR.ts
        translations/qenna_en.ts
        translations/qenna_es.ts
        translations/qenna_it.ts
        translations/qenna_fr.ts
    SOURCE_TARGETS qenna-writer
)

# Traduções do próprio Qt (botões padrão como Fechar/Cancelar, menu de
# copiar/colar dos campos): embutidas no binário, porque o instalador não
# leva a pasta translations/ do Qt. Sem elas esses textos saem em inglês.
get_target_property(_qt_qmake_for_tr Qt6::qmake IMPORTED_LOCATION)
get_filename_component(_qt_tr_dir "${_qt_qmake_for_tr}/../../translations" ABSOLUTE)
set(_qtbase_qms "")
foreach(_l pt_BR es it fr)
    if(EXISTS "${_qt_tr_dir}/qtbase_${_l}.qm")
        list(APPEND _qtbase_qms "${_qt_tr_dir}/qtbase_${_l}.qm")
    endif()
endforeach()
if(_qtbase_qms)
    qt_add_resources(qenna-writer "qtbase_i18n" PREFIX "/i18n" BASE "${_qt_tr_dir}" FILES ${_qtbase_qms})
endif()

target_link_libraries(qenna-writer PRIVATE
    Qt6::Core
    Qt6::Gui
    Qt6::Widgets
    Qt6::Svg
    Qt6::Multimedia
    Qt6::Network
    Qt6::TextToSpeech
    Qt6::Qml
    hunspell
    mypaint
    ZLIB::ZLIB
)

if(WIN32)
    target_link_libraries(qenna-writer PRIVATE dwmapi)
endif()
if(APPLE)
    target_sources(qenna-writer PRIVATE src/WindowChromeMac.mm)
    target_link_libraries(qenna-writer PRIVATE "-framework AppKit")
endif()

target_compile_definitions(qenna-writer PRIVATE
    DEV_ASSETS_DIR="${CMAKE_SOURCE_DIR}/src/assets"
    APP_VERSION="${APP_VERSION_STRING}"
)

set_target_properties(qenna-writer PROPERTIES
    WIN32_EXECUTABLE ON
    MACOSX_BUNDLE ON
)

# Mac: o nome que aparece no menu do sistema e no Finder vem do CFBundleName
# (sem ele, o menu mostrava "qenna-writer"), e o ícone do Dock vem do .icns.
if(APPLE)
    set(QENNA_ICNS "${CMAKE_SOURCE_DIR}/resources/qenna.icns")
    set_source_files_properties("${QENNA_ICNS}" PROPERTIES MACOSX_PACKAGE_LOCATION Resources)
    target_sources(qenna-writer PRIVATE "${QENNA_ICNS}")
    set_target_properties(qenna-writer PROPERTIES
        MACOSX_BUNDLE_BUNDLE_NAME "Qenna Writer"
        MACOSX_BUNDLE_GUI_IDENTIFIER "com.phlobato.qennawriter"
        MACOSX_BUNDLE_ICON_FILE "qenna.icns"
        MACOSX_BUNDLE_BUNDLE_VERSION "${APP_VERSION_STRING}"
        MACOSX_BUNDLE_SHORT_VERSION_STRING "${APP_VERSION_STRING}"
        MACOSX_BUNDLE_COPYRIGHT "P.H. Lobato"
    )
endif()

# Onde ficam os assets lidos do disco: ao lado do exe no Windows; no Mac em
# Contents/Resources, porque pasta dentro de Contents/MacOS quebra a assinatura
# do pacote (ver appAssetsDir() em src/AppPaths.h).
if(APPLE)
    set(QENNA_ASSETS_DEST "$<TARGET_BUNDLE_CONTENT_DIR:qenna-writer>/Resources")
else()
    set(QENNA_ASSETS_DEST "$<TARGET_FILE_DIR:qenna-writer>")
endif()

# Assets que o app lê do DISCO em runtime (não do .qrc) e que o instalador pega
# do diretório de build. Sem cópia automática, esse diretório congela no dia em
# que alguém copiou à mão: em 2026-09-10 o build-release ainda tinha o logo de
# maio (a arte do nome ANTIGO, "Mira") e 10 imagens de tema a menos que a fonte,
# e era isso que ia dentro do instalador publicado.
# copy_directory_if_different não recopia o que não mudou, então o custo por
# build é desprezível.
# Sincroniza os assets de runtime num alvo PRÓPRIO, que roda em toda build.
# Amarrar isso ao POST_BUILD do executável não bastava: quando só os assets
# mudam, o ninja não relinka nada, o POST_BUILD nunca dispara e o instalador sai
# com o conteúdo antigo — exatamente o que já tinha acontecido com o logo do
# nome anterior. copy_directory_if_different não recopia o que está igual, então
# rodar sempre é barato.
add_custom_target(sync-runtime-assets ALL)
# As artes do Q do Main Menu são lidas da pasta em runtime: imagem nova na pasta
# vira arte nova no app. copy_directory só acrescenta, então uma arte apagada da
# fonte continuaria rodando na build (e indo pro instalador). Zera a pasta antes
# pra ela espelhar a fonte nos dois sentidos.
add_custom_command(TARGET sync-runtime-assets POST_BUILD
    COMMAND ${CMAKE_COMMAND} -E rm -rf "${QENNA_ASSETS_DEST}/logo/main-menu-Q"
    COMMENT "Espelhando as artes do Q do Main Menu"
    VERBATIM)
foreach(asset_dir logo fonts spell ambience-sounds theme-images thesaurus)
    # ambience-sounds não é versionado (93 MB): num clone limpo, como o da
    # compilação do macOS na nuvem, a pasta não existe e a cópia derrubava a build.
    if(NOT EXISTS "${CMAKE_SOURCE_DIR}/src/assets/${asset_dir}")
        message(STATUS "Assets de runtime ausentes, pulando: ${asset_dir}")
        continue()
    endif()
    add_custom_command(TARGET sync-runtime-assets POST_BUILD
        COMMAND ${CMAKE_COMMAND} -E copy_directory_if_different
                "${CMAKE_SOURCE_DIR}/src/assets/${asset_dir}"
                "${QENNA_ASSETS_DEST}/${asset_dir}"
        COMMENT "Sincronizando assets de runtime: ${asset_dir}"
        VERBATIM)
endforeach()
# O módulo de voz (Ler em voz alta) não existia quando as DLLs do Qt foram
# copiadas à mão pra pasta de build, e plugin que falta não dá erro de link:
# o app abre e a feature simplesmente não aparece. Copiar aqui garante que
# build limpa e instalador saiam com ela — mesmo problema que já mordeu com
# assets de tema ficando pra trás na release.
if(WIN32)
    get_target_property(_qt_tts_dll Qt6::TextToSpeech IMPORTED_LOCATION_RELEASE)
    if(NOT _qt_tts_dll)
        get_target_property(_qt_tts_dll Qt6::TextToSpeech IMPORTED_LOCATION)
    endif()
    if(_qt_tts_dll AND EXISTS "${_qt_tts_dll}")
        add_custom_command(TARGET sync-runtime-assets POST_BUILD
            COMMAND ${CMAKE_COMMAND} -E copy_if_different
                    "${_qt_tts_dll}" "$<TARGET_FILE_DIR:qenna-writer>/"
            COMMENT "Sincronizando runtime de voz: Qt6TextToSpeech"
            VERBATIM)
    endif()
    # Temas de roteiro (15/12/2026): o motor de JavaScript do Qt (Qt6Qml).
    get_target_property(_qt_qml_dll Qt6::Qml IMPORTED_LOCATION_RELEASE)
    if(NOT _qt_qml_dll)
        get_target_property(_qt_qml_dll Qt6::Qml IMPORTED_LOCATION)
    endif()
    if(_qt_qml_dll AND EXISTS "${_qt_qml_dll}")
        add_custom_command(TARGET sync-runtime-assets POST_BUILD
            COMMAND ${CMAKE_COMMAND} -E copy_if_different
                    "${_qt_qml_dll}" "$<TARGET_FILE_DIR:qenna-writer>/"
            COMMENT "Sincronizando o motor dos temas de roteiro: Qt6Qml"
            VERBATIM)
    endif()
    # Plugin SAPI: sem ele o QTextToSpeech nasce em estado Error e a feature
    # se desliga sozinha.
    get_target_property(_qt_bin Qt6::qmake IMPORTED_LOCATION)
    if(_qt_bin)
        get_filename_component(_qt_bin_dir "${_qt_bin}" DIRECTORY)
        set(_qt_tts_plugin "${_qt_bin_dir}/../plugins/texttospeech/qtexttospeech_sapi.dll")
        if(EXISTS "${_qt_tts_plugin}")
            # copy_if_different não cria a pasta de destino: sem o
            # make_directory, uma build limpa (ex.: build-release) falha aqui.
            add_custom_command(TARGET sync-runtime-assets POST_BUILD
                COMMAND ${CMAKE_COMMAND} -E make_directory
                        "$<TARGET_FILE_DIR:qenna-writer>/texttospeech"
                COMMAND ${CMAKE_COMMAND} -E copy_if_different
                        "${_qt_tts_plugin}"
                        "$<TARGET_FILE_DIR:qenna-writer>/texttospeech/"
                COMMENT "Sincronizando runtime de voz: plugin SAPI"
                VERBATIM)
        endif()
    endif()
endif()

add_dependencies(sync-runtime-assets qenna-writer)
