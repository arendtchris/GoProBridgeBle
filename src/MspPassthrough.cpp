#include "MspPassthrough.h"
#include "config.h"

void MspPassthrough::begin(HardwareSerial& fcSerial, int8_t fcRx, int8_t fcTx,
                           HardwareSerial& auSerial, int8_t auRx, int8_t auTx,
                           uint32_t baud)
{
  fc_ = &fcSerial;
  au_ = &auSerial;
  baud_ = baud;

  // FC UART always owned here. AU UART may already be started by MSP::begin().
  fc_->begin(baud, SERIAL_8N1, fcRx, fcTx);
  if (au_ != fc_) {
    // Safe to call again if MSP already started AU — HardwareSerial reconfigures.
    au_->begin(baud, SERIAL_8N1, auRx, auTx);
  }
  fcParser_.reset();
  auParser_.reset();
  ready_ = true;

  Serial.println("[MSP-PT] Passthrough started");
  Serial.printf("  FC  RX=%d TX=%d\n", fcRx, fcTx);
  Serial.printf("  AU  RX=%d TX=%d\n", auRx, auTx);
  Serial.printf("  baud=%lu\n", (unsigned long)baud);
}

void MspPassthrough::update()
{
  if (!ready_ || !fc_ || !au_)
    return;

  // FC → AU (+ parse for STATUS/RC)
  while (fc_->available()) {
    const uint8_t b = (uint8_t)fc_->read();
    au_->write(b);

    MspFrame frame;
    if (fcParser_.feed(b, frame) && frame.valid) {
      if (fcFrameCb_)
        fcFrameCb_(frame);
    }
  }

  // AU → FC (transparent; parse optional)
  while (au_->available()) {
    const uint8_t b = (uint8_t)au_->read();
    fc_->write(b);
    MspFrame frame;
    (void)auParser_.feed(b, frame);
  }
}

void MspPassthrough::requestFcV1(uint8_t cmd)
{
  if (!ready_ || !fc_)
    return;
  // Minimal MSP v1 request: $<M><size><cmd><checksum>
  const uint8_t size = 0;
  uint8_t checksum = size ^ cmd;
  fc_->write('$');
  fc_->write('M');
  fc_->write('<');
  fc_->write(size);
  fc_->write(cmd);
  fc_->write(checksum);
}

void MspPassthrough::injectDisplayPortOsd(const char* line0, const char* line1,
                                          const char* line2, const char* line3,
                                          uint8_t col)
{
  if (!airMsp_)
    return;

  constexpr uint8_t ATTR = 0x00;
  if (line0) airMsp_->sendDisplayPortWrite(0, col, ATTR, line0);
  if (line1) airMsp_->sendDisplayPortWrite(1, col, ATTR, line1);
  if (line2) airMsp_->sendDisplayPortWrite(2, col, ATTR, line2);
  if (line3) airMsp_->sendDisplayPortWrite(3, col, ATTR, line3);
  airMsp_->sendDisplayPortDraw();
}
