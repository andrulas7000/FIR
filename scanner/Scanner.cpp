// FIRScanner <formatName> <fileOrIdentifier> <outFile>
// Writes <PLUGINS> with one PluginDescription per plugin found to outFile, exit code 0.
// If the plugin crashes, only this process dies and PhaseLock marks the file as failed.
#include <juce_audio_processors/juce_audio_processors.h>

int main (int argc, char* argv[])
{
    if (argc < 4)
        return 2;

    juce::ScopedJuceInitialiser_GUI init;
    juce::AudioPluginFormatManager formats;
    juce::addDefaultFormatsToManager (formats);

    for (auto* format : formats.getFormats())
    {
        if (format->getName() != juce::String::fromUTF8 (argv[1]))
            continue;

        juce::OwnedArray<juce::PluginDescription> found;
        format->findAllTypesForFile (found, juce::String::fromUTF8 (argv[2]));

        juce::XmlElement root ("PLUGINS");
        for (auto* d : found)
            root.addChildElement (d->createXml().release());

        return root.writeTo (juce::File (juce::String::fromUTF8 (argv[3]))) ? 0 : 4;
    }
    return 3;
}
