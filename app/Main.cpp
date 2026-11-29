// SWTD AUDIO · R3W1ND
// Standalone app: one window. The engine (and with it the tape) lives as long as the app, so switching
// the language only rebuilds the interface and never stops the recording.

#include <juce_gui_basics/juce_gui_basics.h>

#include "Engine.h"
#include "Lang.h"
#include "MainComponent.h"

namespace swtd::r3w1nd
{
    class MainWindow : public juce::DocumentWindow
    {
    public:
        MainWindow (const juce::String& name, Engine& e, juce::PropertiesFile& s)
            : DocumentWindow (name, swtd::colours::background, DocumentWindow::allButtons), engine (e), settings (s)
        {
            setUsingNativeTitleBar (true);
            buildContent();
            setResizable (true, true);
            setResizeLimits (1180, 800, 10000, 10000);
            const auto saved = settings.getValue ("windowState");
            if (saved.isEmpty() || ! restoreWindowStateFromString (saved))
                centreWithSize (1320, 880);
            setVisible (true);
        }

        ~MainWindow() override
        {
            settings.setValue ("windowState", getWindowStateAsString());
            clearContentComponent();
        }

        void closeButtonPressed() override { juce::JUCEApplication::getInstance()->systemRequestedQuit(); }

    private:
        void buildContent()
        {
            auto* content = new MainComponent (engine);
            content->onLanguageChanged = [this]
            {
                const auto bounds = getBounds();
                clearContentComponent();
                buildContent();
                setBounds (bounds);
            };
            setContentOwned (content, false);
            content->grabKeyboardFocus();
        }

        Engine& engine;
        juce::PropertiesFile& settings;
        JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (MainWindow)
    };

    class Application : public juce::JUCEApplication
    {
    public:
        const juce::String getApplicationName() override    { return JUCE_APPLICATION_NAME_STRING; }
        const juce::String getApplicationVersion() override { return JUCE_APPLICATION_VERSION_STRING; }
        bool moreThanOneInstanceAllowed() override          { return false; }   // two of them would fight over the tape

        void initialise (const juce::String&) override
        {
            juce::PropertiesFile::Options o;
            o.applicationName = "R3W1ND";
            o.folderName = "SWTD AUDIO";
            o.filenameSuffix = ".settings";
            o.osxLibrarySubFolder = "Application Support";
            o.storageFormat = juce::PropertiesFile::storeAsXML;
            properties.setStorageParameters (o);

            auto* settings = properties.getUserSettings();
            if (settings == nullptr || ! settings->isValidFile())
            {
                auto file = o.getDefaultFile();
                if (file.existsAsFile()) file.copyFileTo (file.withFileExtension (".broken"));
                file.deleteFile();
                properties.closeFiles();
                properties.setStorageParameters (o);
                settings = properties.getUserSettings();
            }

            lang::set (lang::fromCode (settings->getValue ("language")));
           #if R3W1ND_SELFTEST
            if (auto lng = juce::SystemStats::getEnvironmentVariable ("R3W1ND_LANG", {}); lng.isNotEmpty()) lang::set (lang::fromCode (lng));
           #endif
            engine = std::make_unique<Engine> (*settings);
            window = std::make_unique<MainWindow> (getApplicationName(), *engine, *settings);
            engine->start();
        }

        void shutdown() override
        {
            window = nullptr;
            engine = nullptr;   // closes the tape cleanly; it stays on disk for the next start
            properties.saveIfNeeded();
        }

        void systemRequestedQuit() override { quit(); }
        void anotherInstanceStarted (const juce::String&) override { if (window != nullptr) window->toFront (true); }

    private:
        juce::ApplicationProperties properties;
        std::unique_ptr<Engine> engine;
        std::unique_ptr<MainWindow> window;
    };
}

START_JUCE_APPLICATION (swtd::r3w1nd::Application)
