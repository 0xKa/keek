qt_add_library(keekcore STATIC)

set_source_files_properties(Metrics.qml TitleButtons.qml PROPERTIES QT_QML_SINGLETON_TYPE TRUE)
set_source_files_properties(${PROJECT_SOURCE_DIR}/data/icons/keek.svg PROPERTIES QT_RESOURCE_ALIAS keek.svg)

qt_add_qml_module(keekcore
    URI Keek
    VERSION 1.0
    OUTPUT_DIRECTORY ${CMAKE_BINARY_DIR}/Keek
    QML_FILES
        AboutPage.qml
        ArchiveView.qml
        AudioView.qml
        CheckMark.qml
        CopyNotice.qml
        EntryList.qml
        FallbackView.qml
        FileOverview.qml
        FileSummary.qml
        FolderView.qml
        GeneralSettingsPage.qml
        ImageView.qml
        KeyScroller.qml
        KeysPage.qml
        LineSelection.qml
        MainWindow.qml
        MarkdownView.qml
        MediaSettingsPage.qml
        MediaView.qml
        Metrics.qml
        Notice.qml
        PageSection.qml
        Popup.qml
        PdfPage.qml
        PdfView.qml
        PreviewSlot.qml
        PreviewView.qml
        ScrollMarker.qml
        SearchBar.qml
        SelectableLine.qml
        SelectionArea.qml
        SettingDescription.qml
        SpaceNotice.qml
        SpaceStatus.qml
        TextChunk.qml
        TextSettingsPage.qml
        TextView.qml
        TitleBarSettingsPage.qml
        TitleButton.qml
        TitleButtonList.qml
        TitleButtons.qml
        TitleMenu.qml
        TitleMenuRow.qml
        VideoView.qml
        WindowPage.qml
    RESOURCES
        ${PROJECT_SOURCE_DIR}/data/icons/keek.svg
    SOURCES
        archiveinfo.cpp
        archiveinfo.h
        archiverenderer.cpp
        controller.cpp
        controller.h
        desktopsettings.cpp
        desktopsettings.h
        dolphinselection.cpp
        dolphinselection.h
        dolphinshortcut.cpp
        dolphinshortcut.h
        dolphinviewsettings.cpp
        dolphinviewsettings.h
        fallbackrenderer.cpp
        filedetails.cpp
        filedetails.h
        fileicon.cpp
        fileicon.h
        folderrenderer.cpp
        folderinfo.cpp
        folderinfo.h
        folderlisting.cpp
        folderlisting.h
        generalsettings.cpp
        generalsettings.h
        imageinfo.cpp
        imageinfo.h
        imagerenderer.cpp
        linenumbergutter.cpp
        linenumbergutter.h
        logging.cpp
        logging.h
        mainwindow.cpp
        mainwindow.h
        markdowndecoration.cpp
        markdowndecoration.h
        markdowndocument.cpp
        markdowndocument.h
        markdownhtml.cpp
        markdownhtml.h
        markdownrenderer.cpp
        markdownsearch.cpp
        markdownsearch.h
        mediarenderers.cpp
        mediasettings.cpp
        mediasettings.h
        matchhighlights.cpp
        matchhighlights.h
        memory.cpp
        memory.h
        pdfpagematches.cpp
        pdfpagematches.h
        pdfrenderer.cpp
        pdfsearch.cpp
        pdfsearch.h
        pdftext.cpp
        pdftext.h
        popupwindow.cpp
        popupwindow.h
        renderer.h
        rendererregistry.cpp
        rendererregistry.h
        searchresults.cpp
        searchresults.h
        settingsdraft.cpp
        settingsdraft.h
        syntaxrepository.cpp
        syntaxrepository.h
        textfile.cpp
        textfile.h
        texthighlighter.cpp
        texthighlighter.h
        textoverlay.cpp
        textoverlay.h
        textrenderer.cpp
        textsearch.cpp
        textsearch.h
        textsettings.cpp
        textsettings.h
        thumbnail.cpp
        thumbnail.h
        titlebarsettings.cpp
        titlebarsettings.h
)

set_target_properties(keekcore PROPERTIES QT_QMLCACHEGEN_ARGUMENTS --only-bytecode)

target_include_directories(keekcore PUBLIC ${CMAKE_CURRENT_SOURCE_DIR})
target_link_libraries(keekcore PUBLIC Qt6::Quick Qt6::DBus KF6::WindowSystem KF6::KIOGui KF6::CoreAddons KF6::ConfigCore KF6::SyntaxHighlighting KF6::Archive Qt6::Concurrent Qt6::Pdf keekconfig)
target_link_libraries(keekcore PRIVATE md4c::md4c-html)
