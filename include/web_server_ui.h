#ifndef WEB_SERVER_UI_H
#define WEB_SERVER_UI_H

#include <Arduino.h>
#include <WebServer.h>

class WebUi {
public:
    void begin();
    void loop();
    bool otaRunning() const;           // an upload is using the link and the flash

private:
    WebServer _server{80};

    void handleRoot();
    void handleApiOtaStatus();         // GET /api/ota/status
    void handleApiRadar();             // GET /api/radar: what both radars report now
    void handleApiHistory();           // GET /api/history: CSV, once a second, last 10 minutes
    void handleApiLd2412(int request);  // POST /api/ld2412/...: settings of the LD2412
    void handleApiResetWifi();         // POST /api/reset-wifi
    void handleOtaUpload();            // POST /update (multipart firmware upload)
    void handleOtaDone();              // POST /update completion: reply, reboot on success
    // Host/Origin check against DNS rebinding and cross-site requests (see
    // .cpp). respond=false: only decide (used inside the upload stream).
    bool requestAllowed(bool mutating, bool respond = true);
};

extern WebUi webUi;

#endif

