#ifndef EDGEHUB_CONNECTION_H
#define EDGEHUB_CONNECTION_H

#include <string>
#include <Socket.h>

#include <sys/types.h>

enum class ConnectionType{
    Http,
    WebSocket
};

//发送状态
struct FileSendState{
    int fd{-1};
    off_t offset{0};                    // 当前读到文件的哪个位置
    std::size_t remaining{0};           // 还剩多少字节
    bool active{false};
};

struct UploadState
{
    int fileFd{-1};

    std::string tempPath;
    std::string finalPath;

    std::size_t expectedBytes{0};

    std::size_t receivedBytes{0};

    bool active{false};
};

enum class ConnectionState{
    Reading,
    Processing,
    Uploading,
    Writing
};

class Connection{
public:
    explicit Connection(Socket Socket, std::uint64_t generation);
    ~Connection();

    int fd() const;
    std::uint64_t generation() const;
    bool readData();
    const std::string& recvBuffer() const;

    void consume(std::size_t length);

    bool closed() const;

    ConnectionType type() const;

    void setType(ConnectionType type);

    std::string& sendBuffer();

    //发送函数
    void appendSendData(std::string data);
    const char* pendingData() const;
    std::size_t pendingSize() const;
    void consumeSent(std::size_t length);
    bool hasPendingData() const;
    void setCloseAfterWrite(bool close);
    bool closeAfterWrite() const;

    bool startFileSend(const std::string& path);
    bool hasPendingFile() const;
    FileSendState& fileSendState();
    void finishFileSend();
    std::size_t pendingFileSize() const;


    ConnectionState state() const;
    void setState(ConnectionState state);


    bool startUpload(const std::string& path, std::size_t expectedBytes);
    bool uploadActive() const;
    UploadState& uploadState();
    bool finishUpload();
    void abortUpload();

private:
    Socket socket_;
    std::uint64_t generation_;
    std::string recvBuffer_;
    std::string sendBuffer_;
    std::size_t sendOffset_{0};
    ConnectionType type_{
        ConnectionType::Http
    };

    bool closed_{false};
    bool closeAfterWrite_{false};

    FileSendState fileSend_;

    UploadState upload_;

    ConnectionState state_{ConnectionState::Reading};
};

#endif