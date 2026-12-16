import os

import cv2

# def show_image_demo(img_path, max_w=1200, max_h=800):
# img = cv2.imread(img_path, cv2.IMREAD_COLOR)
#     if img is None:
#         print(f"Error: Could not read image from {img_path}")
#         return

#     h, w = img.shape[:2]
#     scale = min(1.0, max_w / w, max_h / h)

#     cv2.namedWindow("Image", cv2.WINDOW_NORMAL)
#     cv2.resizeWindow("Image", int(w * scale), int(h * scale))
#     cv2.line(img, (50, 50), (300, 200), (255, 0, 0), 3)
#     cv2.rectangle(img, (100, 100), (350, 300), (0, 255, 0), 2)
#     cv2.rectangle(img, (100, 100), (350, 300), (0, 255, 0), -1)
#     cv2.circle(img, (250, 200), 60, (0, 0, 255), 3)
#     cv2.putText(
#         img, "Hello OpenCV", (50, 100), cv2.FONT_HERSHEY_SIMPLEX, 1, (255, 255, 255), 2
#     )

# cv2.imshow("Image", img)
#     cv2.waitKey(0)
#     cv2.destroyAllWindows()


# if __name__ == "__main__":
#     base_dir = os.path.dirname(__file__)
#     img_path = os.path.join(base_dir, "images", "image.png")
#     show_image_demo(img_path)


# cap = cv2.VideoCapture(0)

# if not cap.isOpened():
#     raise RuntimeError("Camera not available")

# try:
#     while True:
#         ret, frame = cap.read()
#         if not ret:
#             print("Cannot read frame")
#             break
#         cv2.imshow("My Webcam", frame)
#         if cv2.waitKey(1) == ord("q"):
#             break

# finally:
#     cap.release()
#     cv2.destroyAllWindows()


# ==========================================
# ==========================================

# cap = cv2.VideoCapture(0)

# if not cap.isOpened():
#     raise RuntimeError("Camera not available")

# try:
#     while True:
#         ret, frame = cap.read()
#         if not ret:
#             break

#         cv2.rectangle(frame, (100, 100), (300, 300), (0, 255, 0), 2)
#         cv2.putText(
#             frame, "LIVE CAMERA", (20, 50), cv2.FONT_HERSHEY_SIMPLEX, 1, (0, 0, 255), 2
#         )

#         cv2.imshow("Live Processing", frame)
#         if cv2.waitKey(1) == ord("q"):
#             break

# finally:
#     cap.release()
#     cv2.destroyAllWindows()

img_path = r"C:\Harshil_HQ\02_Code\shorts-studio\OpenCV\images\image.png"
img = cv2.imread(img_path)
if img is None:
    raise FileNotFoundError("Image not found")

roi = cv2.selectROI("Select ROI", img, showCrosshair=True, fromCenter=False)

print(roi)

cv2.destroyAllWindows()
