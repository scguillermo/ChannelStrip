// =============================================================================
//  InstanceRegistry.h — registro de todas las instancias del Channel Strip que
//  hay abiertas en el mismo proceso (la sesión de Logic). Permite:
//    · Grupos enlazados: mover un control en una instancia lo mueve en todas
//      las del mismo grupo.
//    · Vista de sesión: nombre de pista, reducción de ganancia y loudness de
//      cada instancia.
//  Las propagaciones solo se originan en el hilo de mensajes (gestos en la
//  interfaz), nunca desde la automatización del hilo de audio.
// =============================================================================
#pragma once

#include <juce_core/juce_core.h>

struct LinkedInstance
{
    virtual ~LinkedInstance() = default;
    virtual int   getLinkGroup() const = 0;          // 0 = sin grupo
    virtual bool  linkSkipsGains() const = 0;
    virtual void  applyLinkedParameter (const juce::String& paramId, float value01) = 0;
    virtual juce::String getInstanceName() const = 0;
    virtual float getDisplayGrDb() const = 0;
    virtual float getDisplayLufs() const = 0;
    virtual bool  isInstanceBypassed() const = 0;

    int instanceNumber = 0;
};

class InstanceRegistry
{
public:
    static InstanceRegistry& get()
    {
        static InstanceRegistry registry;   // uno por proceso
        return registry;
    }

    void add (LinkedInstance* i)
    {
        const juce::ScopedLock sl (lock);
        i->instanceNumber = ++counter;
        instances.addIfNotAlreadyThere (i);
    }

    void remove (LinkedInstance* i)
    {
        const juce::ScopedLock sl (lock);
        instances.removeAllInstancesOf (i);
    }

    template <typename Fn>
    void forEach (Fn&& fn) const
    {
        const juce::ScopedLock sl (lock);
        for (auto* i : instances) fn (*i);
    }

    int size() const { const juce::ScopedLock sl (lock); return instances.size(); }

    void propagate (LinkedInstance* source, const juce::String& paramId, float value01, bool isGain)
    {
        const int group = source->getLinkGroup();
        if (group <= 0) return;
        if (isGain && source->linkSkipsGains()) return;

        juce::Array<LinkedInstance*> targets;
        {
            const juce::ScopedLock sl (lock);
            for (auto* i : instances)
                if (i != source && i->getLinkGroup() == group)
                    targets.add (i);
        }
        for (auto* t : targets)
            t->applyLinkedParameter (paramId, value01);
    }

private:
    InstanceRegistry() = default;
    mutable juce::CriticalSection lock;
    juce::Array<LinkedInstance*> instances;
    int counter = 0;
};
