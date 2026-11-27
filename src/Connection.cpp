#include "Connection.h"

#include <utility>
#include <string>
#include <sys/socket.h>
#include <fcntl.h>
#include <sys/stat.h>
#include <unistd.h>

Connection::Connection(Socket socket, std::uint64_t generation) : socket_(std::move(socket)),generation_(generation){}

Connection::~Connection(){
    finishFileSend();

    if(upload_.active){
        abortUpload();
    }
}

bool Connection::readData(){
    char buffer[4096];

    while(true){
        ssize_t n = ::recv(socket_.fd(), buffer, sizeof(buffer), 0);
        if(n > 0){
            recvBuffer_.append(buffer, static_cast<std::size_t>(n));
            continue;
        }
        if(n == 0){
            closed_ = true;
            return false;
        }
        if(errno == EAGAIN || errno == EWOULDBLOCK){
            return true;
        }
        if(errno == EINTR){
            continue;
        }
        closed_ = true;
        return false;
    }
}

int Connection::fd() const{
    return socket_.fd();
}

std::uint64_t Connection::generation() const{
    return generation_;
}

const std::string& Connection::recvBuffer() const{
    return recvBuffer_;
}

void Connection::consume(std::size_t length){       //写掉一部分
    recvBuffer_.erase(0, length);
}

bool Connection::closed() const{
    return closed_;
}

ConnectionType Connection::type() const{
    return type_;
}

void Connection::setType(ConnectionType type){
    type_ = type;
}

std::string& Connection::sendBuffer(){
    return sendBuffer_;
}

void Connection::appendSendData(std::string data){
    sendBuffer_.append(data);
}

const char* Connection::pendingData() const{
    return sendBuffer_.data() + sendOffset_;
}

std::size_t Connection::pendingSize() const{
    return sendBuffer_.size() - sendOffset_;
}

bool Connection::hasPendingData() const{
    return sendOffset_ < sendBuffer_.size();
}

void Connection::consumeSent(std::size_t length){
    sendOffset_ += length;

    if(sendOffset_ >= sendBuffer_.size()){
        sendBuffer_.clear();
        sendOffset_ = 0;
    }
}

void Connection::setCloseAfterWrite(bool close){
    closeAfterWrite_ = close;
}

bool Connection::closeAfterWrite() const{
    return closeAfterWrite_;
}

bool Connection::startFileSend(const std::string& path){
    int fd = ::open(path.c_str(), O_RDONLY | O_CLOEXEC);
    if(fd < 0){
        return false;
    }
    struct stat st{};

    if(::fstat(fd, &st) < 0){
        ::close(fd);
        return false;
    }

    fileSend_.fd = fd;
    fileSend_.remaining = static_cast<std::size_t>(st.st_size);
    fileSend_.active = true;
    return true;
}

bool Connection::hasPendingFile() const{
    return fileSend_.active && fileSend_.remaining > 0;
}

FileSendState& Connection::fileSendState(){
    return fileSend_;
}

void Connection::finishFileSend(){
    if(fileSend_.fd >= 0){
        ::close(fileSend_.fd);
    }
    fileSend_ = {};
}

std::size_t Connection::pendingFileSize() const{
    return fileSend_.remaining;
}

ConnectionState Connection::state() const{
    return state_;
}

void Connection::setState(ConnectionState state){
    state_ = state;
}

bool Connection::startUpload(const std::string& path, std::size_t expectedBytes){   //打开文件描述符
    upload_.finalPath = path;
    upload_.tempPath = path + ".part";

    int fd = ::open(upload_.tempPath.c_str(), O_WRONLY | O_CREAT | O_TRUNC | O_CLOEXEC, 0644);
    if(fd < 0){
        upload_ = {};
        return false;
    }

    upload_.fileFd = fd;

    upload_.expectedBytes = expectedBytes;
    upload_.receivedBytes = 0;
    upload_.active = true;

    state_ = ConnectionState::Uploading;

    return true;
}

bool Connection::finishUpload(){
    if(upload_.fileFd >= 0){
        ::close(upload_.fileFd);
        upload_.fileFd = -1;
    }

    if(::rename(upload_.tempPath.c_str(), upload_.finalPath.c_str()) < 0){
        return false;
    }

    upload_ = {};
    state_ = ConnectionState::Processing;
    return true;
}

void Connection::abortUpload(){
    if(upload_.fileFd >= 0){
        ::close(upload_.fileFd);
        upload_.fileFd = -1;
    }
    if(!upload_.tempPath.empty()){
        ::unlink(upload_.tempPath.c_str());
    }

    upload_ = {};
    state_ = ConnectionState::Reading;
}

bool Connection::uploadActive() const{
    return upload_.active;
}

UploadState& Connection::uploadState(){
    return upload_;
}