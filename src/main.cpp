#include <Arduino.h>
#include <WiFi.h>
#include <esp_camera.h>
#include <WebServer.h>

const char* ssid = "jiajia";
const char* password = "9812061104";

// ESP32S3_EYE 引脚配置 (与果云ESP32-S3-CAM一致)
#define PWDN_GPIO_NUM    -1
#define RESET_GPIO_NUM   -1
#define XCLK_GPIO_NUM    15
#define SIOD_GPIO_NUM    4
#define SIOC_GPIO_NUM    5

#define Y9_GPIO_NUM      16
#define Y8_GPIO_NUM      17
#define Y7_GPIO_NUM      18
#define Y6_GPIO_NUM      12
#define Y5_GPIO_NUM      10
#define Y4_GPIO_NUM      8
#define Y3_GPIO_NUM      9
#define Y2_GPIO_NUM      11
#define VSYNC_GPIO_NUM   6
#define HREF_GPIO_NUM    7
#define PCLK_GPIO_NUM    13

WebServer server(80);

void handleMJPEG() {
    WiFiClient client = server.client();
    
    client.print("HTTP/1.1 200 OK\r\n");
    client.print("Content-Type: multipart/x-mixed-replace; boundary=frame\r\n");
    client.print("Cache-Control: no-cache\r\n");
    client.print("\r\n");
    
    while (client.connected()) {
        camera_fb_t *fb = esp_camera_fb_get();
        if (!fb || fb->len == 0) {
            if (fb) esp_camera_fb_return(fb);
            continue;
        }
        
        client.printf("--frame\r\nContent-Type: image/jpeg\r\nContent-Length: %d\r\n\r\n", fb->len);
        client.write(fb->buf, fb->len);
        client.print("\r\n");
        
        esp_camera_fb_return(fb);
        yield();
    }
}

void handleCapture() {
    camera_fb_t *fb = esp_camera_fb_get();
    if (!fb || fb->len == 0) {
        server.send(500, "text/plain", "Error");
        if (fb) esp_camera_fb_return(fb);
        return;
    }
    server.sendHeader("Content-Type", "image/jpeg");
    server.send(200);
    server.client().write(fb->buf, fb->len);
    esp_camera_fb_return(fb);
}

void handleRoot() {
    server.send(200, "text/html", 
        "<!DOCTYPE html><html><head><meta charset='UTF-8'><title>Camera</title>"
        "<style>body{font-family:Arial;text-align:center;margin:20px;}</style>"
        "</head><body><h1>ESP32-S3-CAM</h1>"
        "<img src='/stream' style='max-width:100%'>"
        "<p><a href='/capture'>拍照</a></p></body></html>");
}

void setup() {
    Serial.begin(115200);
    Serial.setDebugOutput(true);
    delay(2000);
    
    Serial.println("\n\n====================");
    Serial.println("ESP32-S3-CAM");
    Serial.println("====================");
    
    // 检查PSRAM
    if (psramFound()) {
        Serial.printf("PSRAM: %d KB\n", ESP.getPsramSize() / 1024);
    } else {
        Serial.println("PSRAM未检测到");
    }
    
    // 摄像头配置
    camera_config_t config;
    config.ledc_channel = LEDC_CHANNEL_0;
    config.ledc_timer = LEDC_TIMER_0;
    config.pin_d0 = Y2_GPIO_NUM;
    config.pin_d1 = Y3_GPIO_NUM;
    config.pin_d2 = Y4_GPIO_NUM;
    config.pin_d3 = Y5_GPIO_NUM;
    config.pin_d4 = Y6_GPIO_NUM;
    config.pin_d5 = Y7_GPIO_NUM;
    config.pin_d6 = Y8_GPIO_NUM;
    config.pin_d7 = Y9_GPIO_NUM;
    config.pin_xclk = XCLK_GPIO_NUM;
    config.pin_pclk = PCLK_GPIO_NUM;
    config.pin_vsync = VSYNC_GPIO_NUM;
    config.pin_href = HREF_GPIO_NUM;
    config.pin_sscb_sda = SIOD_GPIO_NUM;
    config.pin_sscb_scl = SIOC_GPIO_NUM;
    config.pin_pwdn = PWDN_GPIO_NUM;
    config.pin_reset = RESET_GPIO_NUM;
    config.xclk_freq_hz = 20000000;
    config.pixel_format = PIXFORMAT_JPEG;
    config.grab_mode = CAMERA_GRAB_WHEN_EMPTY;
    config.fb_location = CAMERA_FB_IN_PSRAM;
    config.jpeg_quality = 12;
    config.fb_count = 1;
    
    // 如果有PSRAM，使用更高配置
    if (psramFound()) {
        config.frame_size = FRAMESIZE_SVGA;  // 800x600 更流畅
        config.jpeg_quality = 10;
        config.fb_count = 2;
        config.grab_mode = CAMERA_GRAB_LATEST;
        Serial.println("PSRAM模式: SVGA");
    } else {
        config.frame_size = FRAMESIZE_SVGA;
        config.fb_location = CAMERA_FB_IN_DRAM;
        Serial.println("无PSRAM模式: SVGA");
    }
    
    esp_err_t err = esp_camera_init(&config);
    if (err != ESP_OK) {
        Serial.printf("摄像头初始化失败: 0x%x\n", err);
        return;
    }
    Serial.println("摄像头初始化成功!");
    
    // 传感器设置
    sensor_t *s = esp_camera_sensor_get();
    s->set_vflip(s, 1);
    s->set_brightness(s, 1);
    
    // WiFi连接
    Serial.printf("\n连接WiFi: %s\n", ssid);
    WiFi.begin(ssid, password);
    WiFi.setSleep(false);
    while (WiFi.status() != WL_CONNECTED) { delay(500); Serial.print("."); }
    Serial.printf("\nIP: %s\n", WiFi.localIP().toString().c_str());
    
    server.on("/", handleRoot);
    server.on("/stream", handleMJPEG);
    server.on("/capture", handleCapture);
    server.begin();
    
    Serial.println("\n服务器启动!");
    Serial.println("====================\n");
}

void loop() {
    server.handleClient();
}
