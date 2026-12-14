#ifndef STLP_INTERFACE_H_
#define STLP_INTERFACE_H_

// External components
#include <utility/IntervalTimer.h>
#include <utility/Sliceable.h>
#include <utility/CircularQ.h>


class S2LPInterface : public Sliceable {
private:

    bool m_initialized;
    IntervalTimer m_timer;
public:
    S2LPInterface();
    virtual ~S2LPInterface();
    virtual const char* sliceName( void) { return "S2LPInterface"; }
    virtual void init();
    virtual void slice(void);
    void initRadio();
    void start();

};



#endif // STLP_INTERFACE_H_