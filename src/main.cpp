#include <Arduino.h>
#include <WiFi.h>
#include <WiFiClientSecure.h>
#include <UniversalTelegramBot.h>
#include <ArduinoJson.h>
#include <Keypad.h>
#include <Wire.h>
#include <Adafruit_GFX.h>
#include <Adafruit_SSD1306.h>
//wifi và bot
#define WIFI_SSID "CrotWifi"
#define WIFI_PASS "29062007"
#define BOT_TOKEN "8892398073:AAH2Q-MIajnD2k09qmqrLRjkWbnOkZSwjqE"
#define CHAT_ID_CHUTHE "6405491655"//id của người nhận tin nhắn duy nhất

WiFiClientSecure client;
UniversalTelegramBot bot(BOT_TOKEN, client);

//định nghĩa chân pin
//#define CHAN_PIR 34
#define CHAN_CUA 32
#define CHAN_NUT_NHAN 19
#define CHAN_COI 5
#define CHAN_LED_R 16
#define CHAN_LED_G 17
#define CHAN_LED_B 18
#define CHAN_RELAY 4

//bàn phím
const byte SO_HANG = 4;
const byte SO_COT = 3;
char phimBam[SO_HANG][SO_COT] = 
{
  {'1', '2', '3'},
  {'4', '5', '6'},
  {'7', '8', '9'},
  {'*', '0', '#'}
};
byte chanHang[SO_HANG] = {13, 12, 14, 27};
byte chanCot[SO_COT] = {26, 25, 33};
Keypad banPhim = Keypad(makeKeymap(phimBam), chanHang, chanCot, SO_HANG, SO_COT);

//màn hình
#define SCREEN_WIDTH 128
#define SCREEN_HEIGHT 64
Adafruit_SSD1306 manHinh(SCREEN_WIDTH, SCREEN_HEIGHT, &Wire, -1);

/*các biến toàn cục để quản lý các trạng thái*/
String matKhauHeThong = "000000";
String chuoiNhap = "";

//biến quản lý màn hình
bool manHinhDangSang = false;
unsigned long thoiDiemTuongTacCuoi = 0;
int cheDoDoiMatKhau = 0;//0 là bình thường 1 là chờ nhập mk cũ 2 là chờ nhập mk mới

//biến quản lý cửa
bool cuaDangDuocMo = false; 
bool relayDangDong = true;
unsigned long thoiDiemMoKhoa = 0;

//biến cảnh báo nguy hiểm
bool baoDongChongTrom = false;
bool canhBaoQuenDongCua = false;
bool daTatCanhBaoQuenDong = false;

// các biến giao tiếp giữa core 0 và core 1 để đồng bộ thông tin
volatile bool yeuCauMoCuaTuXa = false;
volatile bool yeuCauGuiTinNhanMoCua = false;
volatile bool yeuCauGuiTinNhanDoiMk = false;
volatile bool yeuCauGuiTinNhanTrom = false;

//hàm điều khiển đèn led(rgb chung chân dương nên low là bật)
void dieuKhienLedRGB(int r, int g, int b) 
{
  digitalWrite(CHAN_LED_R, r == 1 ? LOW : HIGH);//đỏ
  digitalWrite(CHAN_LED_G, g == 1 ? LOW : HIGH);//xanh lá
  digitalWrite(CHAN_LED_B, b == 1 ? LOW : HIGH);//xanh dương
}

//hàm vẽ hình khóa đóng 
void veBieuTuongKhoaDong() 
{
  manHinh.drawRect(54, 20, 20, 16, SSD1306_WHITE);
  manHinh.fillRect(58, 26, 4, 6, SSD1306_WHITE); // Lỗ khóa
  manHinh.drawCircle(64, 20, 7, SSD1306_WHITE); // Móc khóa trên
  manHinh.fillRect(54, 20, 20, 10, SSD1306_BLACK); // Xóa nửa dưới hình tròn để tạo móc chữ U
  manHinh.drawFastHLine(54, 20, 20, SSD1306_WHITE); // Kẻ lại mép trên hộp khóa
}
//hàm vẽ hình khóa mở
void veBieuTuongKhoaMo() 
{
  manHinh.drawRect(54, 20, 20, 16, SSD1306_WHITE);
  manHinh.fillRect(58, 26, 4, 6, SSD1306_WHITE); 
  manHinh.drawCircle(71, 20, 7, SSD1306_WHITE); // Móc khóa lệch sang phải (mở)
  manHinh.fillRect(61, 20, 20, 10, SSD1306_BLACK); 
  manHinh.drawFastHLine(54, 20, 20, SSD1306_WHITE); 
}
//hàm logic chính của màn hình
void capNhatManHinh() 
{
  manHinh.clearDisplay();//xóa nội dung cũ
  
  if (cuaDangDuocMo) //nếu cửa được mở
  {
    veBieuTuongKhoaMo();//hình khóa mở
    manHinh.setTextSize(1);//kích thước chữ 1
    manHinh.setTextColor(SSD1306_WHITE);//chữ màu trắng
    manHinh.setCursor(40, 45);//di chuyển con trỏ đến cột 40 hàng 45
    manHinh.print("MOI VAO");//hiện chữ mời vào
  } 
  else if (cheDoDoiMatKhau == 1) //nếu chế độ nhập mk cũ để đổi mk
  {
    manHinh.setTextSize(1);
    manHinh.setTextColor(SSD1306_WHITE);
    manHinh.setCursor(20, 10);
    manHinh.print("NHAP MK HIEN TAI:");
    manHinh.setCursor(35, 30);
    for (int i = 0; i < chuoiNhap.length(); i++) manHinh.print("* ");
  } 
  else if (cheDoDoiMatKhau == 2) //nếu chế độ nhập mk mới để đổi mk
  {
    manHinh.setTextSize(1);
    manHinh.setTextColor(SSD1306_WHITE);
    manHinh.setCursor(30, 10);
    manHinh.print("NHAP MK MOI:");
    manHinh.setCursor(35, 30);
    for (int i = 0; i < chuoiNhap.length(); i++) manHinh.print("* ");
  } 
  else //khi bình thường
  {
    veBieuTuongKhoaDong();
    manHinh.setTextSize(1);
    manHinh.setTextColor(SSD1306_WHITE);
    manHinh.setCursor(28, 45);
    for (int i = 0; i < 6; i++) 
    {
      if (i < chuoiNhap.length()) 
      {
        manHinh.print("* ");
      } 
      else 
      {
        manHinh.print("_ ");
      }
    }
  }
  manHinh.display();//xuất dữ liệu ra màn hình
}
//hàm bật sáng màn hình
void danhThucManHinh() 
{
  manHinhDangSang = true;
  thoiDiemTuongTacCuoi = millis();
}

//hàm logic mở khóa
void thucHienMoKhoa() 
{
  cuaDangDuocMo = true;
  relayDangDong = false;
  canhBaoQuenDongCua = false;
  daTatCanhBaoQuenDong = false;
  baoDongChongTrom = false;
  thoiDiemMoKhoa = millis();
  
  digitalWrite(CHAN_RELAY, LOW); // Mở chốt cửa
  yeuCauGuiTinNhanMoCua = true;
  
  danhThucManHinh();
  capNhatManHinh();
}
//hàm thưc hiện trên core 0 và xử lý tin nhắn từ bot telegram

void xuLyTelegramTask(void *pvParameters) 
{
  client.setInsecure(); // Bỏ qua xác minh SSL
  for (;;) 
  {
    if (WiFi.status() == WL_CONNECTED) 
    {
      // 1. Kiểm tra tin nhắn mới
      int numNewMessages = bot.getUpdates(bot.last_message_received + 1);
      while (numNewMessages) 
      {
        for (int i = 0; i < numNewMessages; i++) 
        {
          String chat_id = bot.messages[i].chat_id;
          String text = bot.messages[i].text;

          // Chỉ phản hồi ID hợp lệ
          if (chat_id != CHAT_ID_CHUTHE) continue;

          if (text == "/batdau") 
          {
            String huongDan = "HƯỚNG DẪN SỬ DỤNG CỬA THÔNG MINH\n\n";
            huongDan += "/mocua : Mở cửa từ xa\n";
            huongDan += "/doimk [mật_khẩu_mới] : Đổi MK (VD: /doimk 123456)\n";
            bot.sendMessage(chat_id, huongDan, "");
          } 
          else if (text == "/mocua") 
          {
            yeuCauMoCuaTuXa = true; 
            bot.sendMessage(chat_id, "Lệnh mở cửa đã được kích hoạt!", "");
          } 
          else if (text.startsWith("/doimk ")) 
          {
            String mkMoi = text.substring(7);
            if (mkMoi.length() == 6) 
            {
              matKhauHeThong = mkMoi;
              bot.sendMessage(chat_id, "Đổi mật khẩu thành công! Mật khẩu mới: " + mkMoi, "");
            } 
            else 
            {
              bot.sendMessage(chat_id, "Lỗi: Mật khẩu phải có đúng 6 ký tự!", "");
            }
          }
        }
        numNewMessages = bot.getUpdates(bot.last_message_received + 1);
      }

      // 2. Gửi các thông báo từ phần cứng (Core 1 yêu cầu)
      if (yeuCauGuiTinNhanMoCua) 
      {
        bot.sendMessage(CHAT_ID_CHUTHE, "THÔNG BÁO: Cửa vừa được mở!", "");
        yeuCauGuiTinNhanMoCua = false;
      }
      
      if (yeuCauGuiTinNhanDoiMk) 
      {
        //tính năng gửi mk mới
        bot.sendMessage(CHAT_ID_CHUTHE, "THÔNG BÁO: Mật khẩu vừa được đổi từ bàn phím! Mật khẩu mới là: " + matKhauHeThong, "");
        yeuCauGuiTinNhanDoiMk = false;
      }

      if (yeuCauGuiTinNhanTrom) 
      {
        for (int i = 0; i < 10; i++) 
        {
          bot.sendMessage(CHAT_ID_CHUTHE, "CẢNH BÁO: PHÁT HIỆN CỬA MỞ TRÁI PHÉP!!!", "");
          vTaskDelay(200 / portTICK_PERIOD_MS);
        }
        yeuCauGuiTinNhanTrom = false;
      }
    }
    // Tránh quá tải CPU và chờ API Telegram
    vTaskDelay(1000 / portTICK_PERIOD_MS); 
  }
}

// ==========================================
// HÀM SETUP
// ==========================================
void setup() 
{
  Serial.begin(115200);
  // Khởi tạo chân I/O
  pinMode(CHAN_CUA, INPUT_PULLUP);
  pinMode(CHAN_NUT_NHAN, INPUT_PULLUP);
  pinMode(CHAN_COI, OUTPUT);
  pinMode(CHAN_RELAY, OUTPUT);
  pinMode(CHAN_LED_R, OUTPUT);
  pinMode(CHAN_LED_G, OUTPUT);
  pinMode(CHAN_LED_B, OUTPUT);
  // Trạng thái mặc định ban đầu
  digitalWrite(CHAN_RELAY, HIGH); // Mặc định khóa cửa
  digitalWrite(CHAN_COI, LOW);    // Tắt còi
  dieuKhienLedRGB(0, 0, 0);       // Tắt LED RGB
  // Khởi tạo OLED 
  Wire.begin(21, 22);
  if(!manHinh.begin(SSD1306_SWITCHCAPVCC, 0x3C))//kiểm tra màn hình nhận hay không
  {
    Serial.println("Loi OLED!");
    for(;;);
  }
  manHinh.clearDisplay();
  manHinh.display();
  // kết nối mạng
  WiFi.begin(WIFI_SSID, WIFI_PASS);
  while (WiFi.status() != WL_CONNECTED) 
  {
    delay(500);
    Serial.print(".");
  }
  Serial.println("\nWiFi Connected!");
  //chạy bot tele trên core 0(tên hàm-tên định danh-bộ nhớ 10000 byte-ko đầu vào-độ ưu tiên bình thường-chạy liên tục-core id)
  xTaskCreatePinnedToCore(xuLyTelegramTask,"Telegram Task",10000,NULL,1,NULL,0);                 
}

//hàm loop lặp chính chạy trên core 1 để sử lý logic khóa 
void loop() 
{
  //1.kiểm tra yc mở cửa từ xa
  if (yeuCauMoCuaTuXa) 
  {
    thucHienMoKhoa();
    yeuCauMoCuaTuXa = false;
  }
  //tắt màn hình nếu quá 15 giây để tiết kiệm điện
  if (manHinhDangSang && millis() - thoiDiemTuongTacCuoi > 15000)
  {
    manHinhDangSang = false;
    chuoiNhap = "";
    cheDoDoiMatKhau = 0; // Reset chế độ
    manHinh.clearDisplay();
    manHinh.display();
  }
  //3. xử lý bàn phím 
  char phim = banPhim.getKey();
  if (phim) 
  {
    danhThucManHinh();
    // Logic nhập liệu
    if (phim == '*') //hàm nếu muốn đổi mật khẩu bằng cách ấn ***
    {
      if (chuoiNhap == "**") 
      {
        chuoiNhap = "***";
        cheDoDoiMatKhau = 1; //chế độ chờ mk cũ
        chuoiNhap = ""; 
      } 
      else if (chuoiNhap == "*" || chuoiNhap == "") 
      {
        chuoiNhap += "*"; 
      } 
      else 
      {
        chuoiNhap = "";
      }
    } 
    else if (phim == '#') //phím # xác nhận đã nhập
    {
      if (cheDoDoiMatKhau == 1) //nếu truỗi nhập đang ở chế độ nhập mk cũ để đổi mk
      { 
        if (chuoiNhap == matKhauHeThong) //mk đúng thì chuyển sang chế độ nhập mk mới
        {
          cheDoDoiMatKhau = 2; 
          chuoiNhap = "";
        } 
        else //sai thì về chế độ bình thường
        {
          cheDoDoiMatKhau = 0; 
          chuoiNhap = "";
        }
      } 
      else if (cheDoDoiMatKhau == 2) //nếu truỗi nhập đang ở chế độ nhập mk mới để đổi mk
      { 
        if (chuoiNhap.length() == 6)
        {
          matKhauHeThong = chuoiNhap;
          yeuCauGuiTinNhanDoiMk = true; // Kích hoạt cờ gửi tin nhắn (Bao gồm mật khẩu mới)
        }
        cheDoDoiMatKhau = 0;
        chuoiNhap = "";
      } 
      else //khi ở chế độ bình thường
      { 
        if (chuoiNhap == matKhauHeThong) 
        {
          thucHienMoKhoa();
        }
        chuoiNhap = "";
      }
    } 
    else //nhập kí tự
    {
      // Nhập các số 0-9
      if (chuoiNhap.length() < 6 && chuoiNhap != "*" && chuoiNhap != "**") 
      {
        chuoiNhap += phim;
      }
    }
    if (manHinhDangSang) capNhatManHinh();
  }

  // Đọc cảm biến cửa (LOW là đóng, HIGH là mở)
  bool cuaDangMoVatLy = (digitalRead(CHAN_CUA) == HIGH);

  // 4. Logic thời gian đóng mở cửa
  if (cuaDangDuocMo) 
  {
    //15 giây sau khi mở chốt sẽ đóng chốt relay lại bởi khóa là khóa từ mở lâu sẽ nóng và nhanh hư
    if (!relayDangDong && millis() - thoiDiemMoKhoa >= 15000) 
    {
      digitalWrite(CHAN_RELAY, HIGH); // Đóng chốt
      relayDangDong = true;
    }

    if (relayDangDong) 
    {
      //khi đã đóng chốt thì đợi thêm 30 giây nữa xem cửa thực tế đã đóng chưa tổng là 45 giây
      //nếu như sau 45 giây tổng chưa đóng cửa thì sẽ phát cảnh báo quên đóng cửa
      if (cuaDangMoVatLy) 
      {
        if (millis() - thoiDiemMoKhoa >= 45000 && !daTatCanhBaoQuenDong) 
        {
          canhBaoQuenDongCua = true;
        }
      } 
      else 
      {
        // Cửa vật lý đã được đóng khít, reset chu trình
        cuaDangDuocMo = false;
        canhBaoQuenDongCua = false;
        daTatCanhBaoQuenDong = false;
        if(manHinhDangSang) capNhatManHinh(); // Update lại hình ổ khóa
      }
    }
  }

  //5.cảnh báo chống trộm khi cửa thực tế mở mà cửa đang đóng
  if (cuaDangMoVatLy && !cuaDangDuocMo && !baoDongChongTrom) 
  {
    baoDongChongTrom = true;
    yeuCauGuiTinNhanTrom = true;
  }

  //6. nhấn nút để tắt cảnh báo quên đóng cửa
  if (digitalRead(CHAN_NUT_NHAN) == LOW) 
  {
    if (canhBaoQuenDongCua) 
    {
      daTatCanhBaoQuenDong = true;
      canhBaoQuenDongCua = false;
    }
  }

  //7. xử lý còi
  if (baoDongChongTrom) 
  {
    digitalWrite(CHAN_COI, HIGH); // Hú liên tục
  } 
  else if (canhBaoQuenDongCua && !daTatCanhBaoQuenDong) 
  {
    digitalWrite(CHAN_COI, (millis() / 500) % 2); 
  } 
  else 
  {
    digitalWrite(CHAN_COI, LOW);
  }

  //8. logic đèn sáng
  if (baoDongChongTrom || (cuaDangMoVatLy && !daTatCanhBaoQuenDong)) 
  {
    dieuKhienLedRGB(1, 0, 0); 
  } 
  else if (!cuaDangMoVatLy) 
  {
    dieuKhienLedRGB(0, 1, 0);
  } 
  else if (daTatCanhBaoQuenDong && cuaDangMoVatLy) 
  {
    dieuKhienLedRGB(0, 0, 1);
  }

  delay(20); 
}